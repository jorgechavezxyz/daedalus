/*
Copyright (C) 2006,2007 StrmnNrmn

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.

*/


#include "Base/Types.h"

#include <pspdebug.h>
#include <stdlib.h>


#include <pspctrl.h>
#include <psprtc.h>
#include <psppower.h>
#include <pspsdk.h>
#include <pspdisplay.h>
#include <pspgu.h>
#include <pspge.h>
#include <pspfpu.h>
#include <pspkernel.h>
#include <kubridge.h>
#include <pspsysmem.h>

#include "Interface/ConfigOptions.h"
#include "Interface/Cheats.h"
#include "Core/CPU.h"
#include "Core/TLB.h"
#include "Core/CPU.h"
#include "Core/Memory.h"
#include "Ultra/ultra_rcp.h"
#include "Core/PIF.h"
#include "Ultra/ultra_R4300.h"
#include "RomFile/RomSettings.h"
#include "RomFile/RomFileMemory.h"
#include "Core/Save.h"
#include "Debug/DBGConsole.h"
#include "Debug/DebugLog.h"
#include "Graphics/GraphicsContext.h"
#include "HLEGraphics/DLParser.h"
#include "HLEGraphics/DisplayListDebugger.h"
#include "HLEGraphics/TextureCache.h"
#include "Input/InputManager.h"
#include "Interface/RomDB.h"
#include "UI/UIScript.h"
#include "UI/DrawText.h"
#include "UI/MainMenuScreen.h"
#include "UI/PauseScreen.h"
#include "UI/SplashScreen.h"
#include "UI/UIContext.h"
#include <iostream>
#include <cstring>
#include <malloc.h>
#include <unistd.h>
#include <cstdio>

#include "System/SystemInit.h"
#include "Utility/BatchTest.h"

#include "Utility/ModulePSP.h"
#include "Interface/Preferences.h"
#include "Utility/Profiler.h"
#include "System/Thread/Thread.h"
#include "Utility/Translate.h"
#include "Utility/Timer.h"


#include <filesystem>

#ifdef DAEDALUS_SDL
#include <SDL2/SDL.h>
#else

// PSP64 product identity changes Copyright (C) 2026 jorgechavezxyz
PSP_MODULE_INFO( PSP64 1.0.0, 0, 1, 0 );
PSP_MAIN_THREAD_ATTR( PSP_THREAD_ATTR_USER | PSP_THREAD_ATTR_VFPU );
#endif


extern "C"
{
	/* Video Manager functions */
	int pspDveMgrCheckVideoOut();
	int pspDveMgrSetVideoOut(int, int, int, int, int, int, int);
}

/* Kernel Exception Handler functions */

extern void VolatileMemInit();

/* Video Manager functions */
extern int HAVE_DVE;
extern int PSP_TV_CABLE;
extern int PSP_TV_LACED;

bool g32bitColorMode = false; // We might be able to ditch this soon. Phat exclusive.
bool PSP_IS_SLIM = false;

PSP_HEAP_SIZE_KB(-256);

#ifdef DAEDALUS_STARTUP_LOG
#include <cstdarg>
extern "C" void StartupLog( const char * fmt, ... )
{
	if( FILE * f = fopen( "startup.log", "a" ) )
	{
		va_list args; va_start( args, fmt ); vfprintf( f, fmt, args ); va_end( args );
		fputc( '\n', f );
		fclose( f );
	}
}
#define SLOG(...) StartupLog(__VA_ARGS__)
#else
#define SLOG(...) do {} while(0)
#endif

// HOME button: without a registered exit callback the PSP can't quit homebrew from the
// HOME menu (upstream never registered one).
static int ExitCallback( int, int, void * )
{
	sceKernelExitGame();
	return 0;
}

static int CallbackThread( SceSize, void * )
{
	int cbid = sceKernelCreateCallback( "Exit Callback", ExitCallback, nullptr );
	sceKernelRegisterExitCallback( cbid );
	sceKernelSleepThreadCB();
	return 0;
}

static void SetupExitCallback()
{
	int thid = sceKernelCreateThread( "daedalus_exit_cb", CallbackThread, 0x11, 0xFA0, PSP_THREAD_ATTR_USER, nullptr );
	if( thid >= 0 )
		sceKernelStartThread( thid, 0, nullptr );
}

#ifdef DAEDALUS_STARTUP_LOG
// Diagnostics: log emulator state every 2 seconds from a high-priority thread, so a hang or
// crash (when no frames are drawn and bench.log stops) still leaves a trail.
extern u32 Dynamo_GetFragmentCount();
#include "Utility/BenchTimers.h"
static int WatchdogThread( SceSize, void * )
{
	u32 tick = 0;
	for(;;)
	{
		sceKernelDelayThread( 2000000 );
		tick += 2;
		if( FILE * f = fopen( "watchdog.log", "a" ) )
		{
			fprintf( f, "t=%us pc=%08x vi=%u count=%08x stufftodo=%08x free=%uKB fragments=%u partial=%u flushes(req/count/buf/hot)=%u/%u/%u/%u\n",
				tick, gCPUState.CurrentPC, CPU_GetVerticalInterruptCount(), gCPUState.CPUControl[C0_COUNT]._u32, gCPUState.GetStuffToDo(),
				PSP_GetLargestFreeBlock() / 1024, Dynamo_GetFragmentCount(), gBenchPartialInvalidations,
				gBenchFlushReasons[0], gBenchFlushReasons[1], gBenchFlushReasons[2], gBenchFlushReasons[3] );
			fclose( f );
		}
	}
	return 0;
}
static void StartWatchdog()
{
	remove( "watchdog.log" );
	int thid = sceKernelCreateThread( "daedalus_watchdog", WatchdogThread, 0x10, 0x2000, PSP_THREAD_ATTR_USER, nullptr );
	if( thid >= 0 ) sceKernelStartThread( thid, 0, nullptr );
}
#endif

static bool	Initialize()
{
	SLOG("Initialize: start");
#ifdef DAEDALUS_STARTUP_LOG
	{
		struct mallinfo mi = mallinfo();
		const u32 largest = PSP_GetLargestFreeBlock();
		SLOG("memory: heap used %uKB, largest free %uKB, heap end ~%p (0x0A000000 = 24MB layout, 0x0C000000 = 64MB layout)",
			(u32)mi.uordblks / 1024, largest / 1024, (u8*)sbrk( 0 ) + largest );
	}
#endif
	SetupExitCallback();
#ifdef DAEDALUS_STARTUP_LOG
	StartWatchdog();
#endif
	{ int r = scePowerSetClockFrequency(333, 333, 166); SLOG("clock 333 -> %08x", r); }
	pspFpuSetEnable(0); // Disable FPU Exceptions
	// Flush denormalised results to zero, like the VR4300 with FCSR.FS set (libultra sets it).
	// Recompiled FPU code runs on the PSP FPU: Perfect Dark halves a float until it reaches 0
	// (70046108); a denormal instead later reaches the interpreter as an operand and raises an
	// Unimplemented Operation exception, which stops the thread (stuck at VI ~832).
	pspFpuSetFS(1);
	VolatileMemInit();
	SLOG("VolatileMemInit done");
	pspDebugScreenInit();
	sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);

	#ifdef DAEDALUS_SDL
		if( SDL_Init( SDL_INIT_AUDIO ) < 0 )
	{
		printf( "SDL could not initialize! SDL Error: %s\n", SDL_GetError() );
		return false;
	}
	#endif

	// Detect PSP greater than PSP 1000
	int model = kuKernelGetModel();
	SLOG("kuKernelGetModel -> %d", model);
	bool is_slim = model > 0;
#ifdef DAEDALUS_AUTOLOAD
	// Testing aid: PPSSPP does not implement kubridge, so allow forcing the Slim/Go code path.
	if( FILE * f = fopen( "force_slim.txt", "r" ) ) { fclose( f ); is_slim = true; }
#endif
	if ( is_slim )
	{
		std::cout << "PSP is Slim or higher" << std::endl;
		// Can't use extra memory if ME isn't available
		PSP_IS_SLIM = true;
		g32bitColorMode = true;
		sceGeEdramSetSize(4*1024*1024);
		SLOG("edram set");
		HAVE_DVE = CModule::Load("Plugins/dvemgr.prx");
		SLOG("dvemgr load -> %08x", HAVE_DVE);
		if (HAVE_DVE >= 0)
			PSP_TV_CABLE = pspDveMgrCheckVideoOut();
		if (PSP_TV_CABLE == 1)
			PSP_TV_LACED = 1; // composite cable => interlaced
		else if( PSP_TV_CABLE == 0 )
			CModule::Unload( HAVE_DVE );	// Stop and unload dvemgr.prx since if no video cable is connected
	}

// Crash screen: show the exception (EPC, registers) and offer to save exception.txt instead of
// the PSP hanging or powering off with no trace. Installed in every build (it breaks gdb, so
// leave it out when debugging with gdb).
extern void initExceptionHandler();
	initExceptionHandler();

	HAVE_DVE = (HAVE_DVE < 0) ? 0 : 1; // 0 == no dvemgr, 1 == dvemgr


	SLOG("System_Init start");
	if (!System_Init())
	{
		SLOG("System_Init FAILED");
		return false;
	}
	SLOG("System_Init ok");
	return true;
}


#ifdef DAEDALUS_PROFILE_EXECUTION
static CTimer		gTimer;
#endif

void HandleEndOfFrame()
{
#ifdef DAEDALUS_DEBUG_DISPLAYLIST
	if(DLDebugger_IsDebugging())
		return;
			DPF( DEBUG_FRAME, "********************************************" );
#endif

// How long did the last frame take?
#ifdef DAEDALUS_PROFILE_EXECUTION
	DumpDynarecStats( elapsed_time );
#endif

	//Enter debug menu as soon as select is pressed
	static u32 oldButtons = 0;
	SceCtrlData pad;
	bool		activate_pause_menu = false;
	sceCtrlPeekBufferPositive(&pad, 1);
	pad.Buttons = UIScript_Buttons( pad.Buttons );	// test-only scripted input (no-op in normal builds)

	// If KernelButtons.prx not found. Use select for pause instead
	if(oldButtons != pad.Buttons)
	{
		// if( gCheatsEnabled && (pad.Buttons & PSP_CTRL_SELECT) )
		// {
		// 	CheatCodes_Activate( GS_BUTTON );
		// }

		if(pad.Buttons & PSP_CTRL_SELECT)
				activate_pause_menu = true;
	}

	if(activate_pause_menu)
	{

		CGraphicsContext::Get()->SwitchToLcdDisplay();
		CGraphicsContext::Get()->ClearAllSurfaces();

		auto	p_context = CUIContext::Create();

		if(p_context != NULL)
		{
			auto	pause = CPauseScreen::Create( p_context );
			pause->Run();
			delete p_context;
		}


		// Commit the preferences database before starting to run
		// CPreferences::Get()->Commit();
	}

	//	Reset the elapsed time to avoid glitches when we restart
	#ifdef DAEDALUS_PROFILE_EXECUTION
	gTimer.Reset();
	#endif

}


#ifdef DAEDALUS_AUTOLOAD
extern volatile u32 gAutoloadDLPC;
extern volatile u32 gAutoloadDLCmd0;
extern volatile u32 gAutoloadDLCmd1;
extern volatile u32 gAutoloadDLCount;
extern volatile s32 gAutoloadDLDepth;
extern volatile u32 gAutoloadDLSelfBranchCount;
extern volatile u32 gAutoloadDLSelfBranchAddr;
bool gAutoloadForceInterpreter = false;
u32 gAutoloadWatchLo = 0, gAutoloadWatchHi = 0;	// sixth autoload.txt line "watch <hex addr> <hex len>"
void AutoloadWatchStore( u32 address, u64 value, u32 size )
{
	static u32 lines = 0;
	if( lines >= 20000 ) return;
	if( FILE * f = fopen( "autoload.log", "a" ) )
	{
		++lines;
		fprintf( f, "watch vi=%u pc=%08x addr=%08x size=%u value=%08x%08x\n", CPU_GetVerticalInterruptCount(), gCPUState.CurrentPC,
			address, size, (u32)( value >> 32 ), (u32)value );
		fclose( f );
	}
}
bool gAutoloadRamDump = false;	// fifth autoload.txt line "ramdump": write rdram_stall.bin (8MB) at a graphics stall
bool gAutoloadRspLog = false;		// fourth autoload.txt line "rsplog": log every RSP task (slow)
int gAutoloadAudioMode = -1;
static u32 gAutoloadVbls = 0;
static u64 gAutoloadStartTick = 0;
static int AutoloadWatchdog(SceSize, void *)
{
	u32 last_pc = 0;
	u32 repeated_pc = 0;
	u32 last_vi = 0;
	u32 stalled_vi_samples = 0;
	bool dumped_stall_state = false;
	for(;;)
	{
		sceKernelDelayThread( 2000000 );
		const u32 pc = gCPUState.CurrentPC;
		const u32 vi = gAutoloadVbls;
		if( pc == last_pc ) ++repeated_pc;
		else { last_pc = pc; repeated_pc = 0; }
		if( vi == last_vi ) ++stalled_vi_samples;
		else { last_vi = vi; stalled_vi_samples = 0; }
		if( FILE * f = fopen( "autoload.log", "a" ) )
		{
			fprintf( f, "wd pc=%08x count=%08x vis=%u", pc, gCPUState.CPUControl[C0_COUNT]._u32, vi );
			// Instructions around the sampled PC (no side effects: unmapped addresses print as ?)
			for( s32 o = -8; o <= 8; o += 4 )
			{
				const u32 va = pc + o;
				bool missing = false;
				const u32 pa = ( va >= 0x80000000 && va < 0xC0000000 ) ? ( va & 0x1FFFFFFF ) : TLBEntry::Translate( va, missing );
				if( !missing && pa != 0 && pa < 0x800000 ) fprintf( f, " %08x", *(const u32 *)( g_pu8RamBase + ( pa & ~3u ) ) );
				else fprintf( f, " ?" );
			}
			fprintf( f, "\n" );
			if( gAutoloadDLSelfBranchAddr != 0 )
			{
				const u32 * dl = reinterpret_cast<const u32 *>( g_pu8RamBase + ( gAutoloadDLSelfBranchAddr & 0x007FFFF8 ) );
				fprintf( f, "selfbranch count=%u addr=%08x now=%08x/%08x\n", gAutoloadDLSelfBranchCount, gAutoloadDLSelfBranchAddr, dl[0], dl[1] );
			}
			// Capture any sustained post-boot VI stall, even when the CPU spins
			// through a multi-PC poll loop rather than one fixed instruction.
			if( !dumped_stall_state && vi >= 256 && stalled_vi_samples >= 3 )
			{
				fprintf( f, "stall reason=vi-stalled samples=%u pc=%08x repeated_pc=%u status=%08x cause=%08x epc=%08x badvaddr=%08x\n",
					stalled_vi_samples, pc, repeated_pc,
					gCPUState.CPUControl[12]._u32, gCPUState.CPUControl[13]._u32,
					gCPUState.CPUControl[14]._u32, gCPUState.CPUControl[8]._u32 );
				fprintf( f, "devices sp_status=%08x mi_intr=%08x vi=%08x/%08x/%08x dpc=%08x self_branch_count=%u stufftodo=%08x events=%u\n",
					Memory_SP_GetRegister( SP_STATUS_REG ), Memory_MI_GetRegister( MI_INTR_REG ),
					Memory_VI_GetRegister( VI_STATUS_REG ), Memory_VI_GetRegister( VI_ORIGIN_REG ),
					Memory_VI_GetRegister( VI_WIDTH_REG ), Memory_DPC_GetRegister( DPC_STATUS_REG ),
					gAutoloadDLSelfBranchCount, gCPUState.StuffToDo, gCPUState.NumEvents );
				for( u32 i = 0; i < gCPUState.NumEvents; ++i )
					fprintf( f, "event index=%u type=%u count=%d\n", i,
						static_cast<u32>( gCPUState.Events[i].mEventType ), gCPUState.Events[i].mCount );
				for( u32 i = 0; i < 32; i += 4 )
					fprintf( f, "gpr r%u=%08x%08x r%u=%08x%08x r%u=%08x%08x r%u=%08x%08x\n",
						i, gCPUState.CPU[i]._u32_1, gCPUState.CPU[i]._u32_0,
						i+1, gCPUState.CPU[i+1]._u32_1, gCPUState.CPU[i+1]._u32_0,
						i+2, gCPUState.CPU[i+2]._u32_1, gCPUState.CPU[i+2]._u32_0,
						i+3, gCPUState.CPU[i+3]._u32_1, gCPUState.CPU[i+3]._u32_0 );
				for( u32 address = pc - 16; address <= pc + 16; address += 4 )
				{
					const u32 physical = address & 0x007FFFFC;
					fprintf( f, "code pc=%08x word=%08x\n", address,
						*reinterpret_cast<const u32 *>( g_pu8RamBase + physical ) );
				}
				fprintf( f, "dl pc=%08x cmd=%08x/%08x count=%u depth=%d\n",
					gAutoloadDLPC, gAutoloadDLCmd0, gAutoloadDLCmd1,
					gAutoloadDLCount, gAutoloadDLDepth );
				dumped_stall_state = true;
			}
			fclose( f );
		}
	}
	return 0;
}
static void AutoloadDumpFramebuffer()
{
	// Write the VI framebuffer straight from RDRAM (independent of HLE graphics).
	u32 status = Memory_VI_GetRegister( VI_STATUS_REG );
	u32 origin = Memory_VI_GetRegister( VI_ORIGIN_REG ) & 0x00FFFFFF;
	u32 width  = Memory_VI_GetRegister( VI_WIDTH_REG ) & 0xFFF;
	u32 type   = status & 3;
	if( width == 0 || width > 1024 || type < 2 ) return;
	u32 bpp    = type == 2 ? 2 : 4;
	u32 height = width <= 320 ? 240 : 480;
	if( origin + width * height * bpp > gRamSize ) return;
	char fb_name[32];
	snprintf( fb_name, sizeof(fb_name), gAutoloadRspLog ? "fb%04u.ppm" : "fb.ppm", gAutoloadVbls );	// rsplog runs keep every dump
	FILE * f = fopen( fb_name, "wb" );
	if( !f ) return;
	fprintf( f, "P6 %u %u 255\n", width, height );
	static u8 row[1024 * 3];
	const u8 * ram = g_pu8RamBase;
	for( u32 y = 0; y < height; ++y )
	{
		for( u32 x = 0; x < width; ++x )
		{
			u32 a = origin + (y * width + x) * bpp;
			u8 r, g, b;
			if( bpp == 2 )
			{
				u16 p = *(const u16 *)(ram + (a ^ 2));
				r = ((p >> 11) & 0x1f) << 3; g = ((p >> 6) & 0x1f) << 3; b = ((p >> 1) & 0x1f) << 3;
			}
			else
			{
				u32 p = *(const u32 *)(ram + a);
				r = p >> 24; g = p >> 16; b = p >> 8;
			}
			row[x*3] = r; row[x*3+1] = g; row[x*3+2] = b;
		}
		fwrite( row, 3, width, f );
	}
	fclose( f );
}
u32 gAutoloadFlips = 0;		// screen flips (UpdateScreen presents) since start
u32 gAutoloadTasks[3] = {};	// RSP tasks started: gfx, audio, other
u32 gAutoloadTaskRing[16][4] = {};	// last non-audio tasks: type, ucode, data_ptr, result
u32 gAutoloadTaskRingPos = 0;
u32 gAutoloadPI[4] = {};		// PI cart->RDRAM DMAs: count, bytes, last cart address, last RDRAM address
u32 gAutoloadDPIntrs = 0;
u32 gAutoloadVideo[3] = {};		// RE2 video ucodes run: resize, decode, fill		// DP interrupts raised (FullSync / RDP job finished)
static void AutoloadVblCallback(void *)
{
	AutoloadDumpFramebuffer();
	// Once per 60 VIs, log progress so headless test runs can be inspected.
	gAutoloadVbls += 64;
	u64 now; sceRtcGetCurrentTick( &now );
	if( FILE * f = fopen( "autoload.log", "a" ) )
	{
		fprintf( f, "vi=%u heap_used=%uKB pc=%08x host_ms=%u vi_status=%08x origin=%08x width=%u flips=%u tasks=%u/%u/%u pi=%u/%u last=%08x->%08x video=%u/%u/%u\n", gAutoloadVbls, (u32)(mallinfo().uordblks / 1024), gCPUState.CurrentPC, (u32)((now - gAutoloadStartTick) / 1000), Memory_VI_GetRegister( VI_STATUS_REG ), Memory_VI_GetRegister( VI_ORIGIN_REG ), Memory_VI_GetRegister( VI_WIDTH_REG ), gAutoloadFlips, gAutoloadTasks[0], gAutoloadTasks[1], gAutoloadTasks[2], gAutoloadPI[0], gAutoloadPI[1], gAutoloadPI[2], gAutoloadPI[3], gAutoloadVideo[0], gAutoloadVideo[1], gAutoloadVideo[2] );
		extern u32 gAutoloadAudioSig[3]; extern u32 gAutoloadAudioOps;
		fprintf( f, "audio sig=%08x/%08x/%08x ops=%08x\n", gAutoloadAudioSig[0], gAutoloadAudioSig[1], gAutoloadAudioSig[2], gAutoloadAudioOps );
		// Graphics tasks stopped while VIs continue: dump the recent tasks and the CPU/interface state once.
		static u32 last_gfx = 0; static bool stall_dumped = false;
		if( gAutoloadTasks[0] > 0 && gAutoloadTasks[0] == last_gfx && !stall_dumped )
		{
			stall_dumped = true;
			if( FILE * r = gAutoloadRamDump ? fopen( "rdram_stall.bin", "wb" ) : nullptr ) { fwrite( g_pu8RamBase, 1, 8 * 1024 * 1024, r ); fclose( r ); }	// native-endian words
			fprintf( f, "gfxstall mi_intr=%08x mi_mask=%08x sp_status=%08x dpc_status=%08x pi_status=%08x dl_suspended=%d dp_intrs=%u gfx=%u\n",
				Memory_MI_GetRegister( MI_INTR_REG ), Memory_MI_GetRegister( MI_INTR_MASK_REG ), Memory_SP_GetRegister( SP_STATUS_REG ),
				Memory_DPC_GetRegister( DPC_STATUS_REG ), Memory_PI_GetRegister( PI_STATUS_REG ), DLParser_IsSuspended() ? 1 : 0, gAutoloadDPIntrs, gAutoloadTasks[0] );
			fprintf( f, "gfxstall count=%08x compare=%08x sr=%08x cause=%08x events=", gCPUState.CPUControl[C0_COUNT]._u32,
				gCPUState.CPUControl[C0_COMPARE]._u32, gCPUState.CPUControl[C0_SR]._u32, gCPUState.CPUControl[C0_CAUSE]._u32 );
			for( u32 i = 0; i < gCPUState.NumEvents; ++i )
				fprintf( f, "%u:%d ", (u32)gCPUState.Events[i].mEventType, gCPUState.Events[i].mCount );
			fprintf( f, "\n" );
			for( u32 i = 0; i < 16; ++i )
			{
				const u32 * e = gAutoloadTaskRing[ ( gAutoloadTaskRingPos + i ) & 15 ];
				fprintf( f, "gfxstall task type=%u ucode=%08x data=%08x result=%u\n", e[0], e[1], e[2], e[3] );
			}
		}
		last_gfx = gAutoloadTasks[0];
		fclose( f );
	}
}
#endif

int main(int argc, char* argv[])
{
	SLOG("main: argc=%d", argc);
	if( Initialize() )
	{
#ifdef DAEDALUS_BATCH_TEST_ENABLED
		if( argc > 1 )
		{
			BatchTestMain( argc, argv );
		}
#else
		//Makes it possible to load a ROM directly without using the GUI
		//There are no checks for wrong file name so be careful!!!
		//Ex. from PSPLink -> ./Daedalus.prx "Roms/StarFox 64.v64" //Corn
#ifdef DAEDALUS_AUTOLOAD
		// Testing aid: boot the ROM path listed in autoload.txt, skipping the UI.
		static char autoload_path[512];
		if( FILE * af = fopen( "autoload.txt", "r" ) )
		{
			if( fgets( autoload_path, sizeof(autoload_path), af ) )
			{
				autoload_path[strcspn( autoload_path, "\r\n" )] = 0;
				if( autoload_path[0] )
				{
					argv[1] = autoload_path;
					argc = 2;
				}
			}
			// Optional second line "interp" disables the dynarec; third line "audio" enables
			// synchronous HLE audio (off by default on PSP).
			char mode[32];
			if( fgets( mode, sizeof(mode), af ) && strncmp( mode, "interp", 6 ) == 0 )
				gAutoloadForceInterpreter = true;
			if( fgets( mode, sizeof(mode), af ) && strncmp( mode, "audio", 5 ) == 0 )
				gAutoloadAudioMode = 2;	// APM_ENABLED_SYNC
			if( fgets( mode, sizeof(mode), af ) && strncmp( mode, "rsplog", 6 ) == 0 )
				gAutoloadRspLog = true;
			if( fgets( mode, sizeof(mode), af ) && strncmp( mode, "ramdump", 7 ) == 0 )
				gAutoloadRamDump = true;
			if( fgets( mode, sizeof(mode), af ) && strncmp( mode, "watch", 5 ) == 0 )
			{
				u32 lo = 0, len = 0;
				if( sscanf( mode + 5, "%x %x", &lo, &len ) == 2 ) { gAutoloadWatchLo = lo & 0x1fffffff; gAutoloadWatchHi = gAutoloadWatchLo + len; }
			}
			fclose( af );
		}
#endif
		if( argc > 1 )
		{
			printf("Loading %s\n", argv[1] );
#ifdef DAEDALUS_AUTOLOAD
			remove( "autoload.log" );
			if( FILE * f = fopen( "autoload.log", "a" ) ) { fprintf( f, "before_open heap_used=%uKB\n", (u32)(mallinfo().uordblks / 1024) ); fclose( f ); }
			sceRtcGetCurrentTick( &gAutoloadStartTick );
			bool opened = System_Open( argv[1] );
			if( FILE * f = fopen( "autoload.log", "a" ) ) { fprintf( f, "open %s -> %d dynarec=%d free_at_heap_init=%uKB largest_malloc_now=%uKB rom_heap=%uKB\n", argv[1], opened, gDynarecEnabled, gRomHeapLargestFreeAtInit / 1024, PSP_GetLargestFreeBlock() / 1024, CROMFileMemory::Get()->GetCapacity() / 1024 ); fprintf( f, "settings name=%s savetype=%s countperop=%u\n", g_ROM.settings.GameName.c_str(), ROM_GetSaveTypeName( g_ROM.settings.SaveType ), gCountPerOp ); fclose( f ); }
			CPU_RegisterVblCallback( &AutoloadVblCallback, nullptr );
			SceUID wd = sceKernelCreateThread( "autoload_wd", AutoloadWatchdog, 0x10, 0x4000, PSP_THREAD_ATTR_USER, nullptr );
			if( wd >= 0 ) sceKernelStartThread( wd, 0, nullptr );
#else
			System_Open( argv[1] );
#endif
			CPU_Run();
			System_Close();
			System_Finalize();
			return 0;
		}
#endif
		SLOG("Translate_Init");
		Translate_Init();
		bool show_splash = true;
		for(;;)
		{
			SLOG("DisplayRomsAndChoose");
			DisplayRomsAndChoose( show_splash );
			SLOG("ROM chosen, CPU_Run");
			show_splash = false;

			CRomDB::Get()->Commit();
			CPreferences::Get()->Commit();

			CPU_Run();
			System_Close();
		}

		System_Finalize();
	}

	return 0;
}
