/*
Copyright (C) 2003 Azimer
Copyright (C) 2001,2006 StrmnNrmn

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

//
//	N.B. This source code is derived from Azimer's Audio plugin (v0.55?)
//	and modified by StrmnNrmn to work with Daedalus PSP. Thanks Azimer!
//	Drop me a line if you get chance :)
//


#include "Base/Types.h"
#include <stdio.h>
#include <new>

#include <pspkernel.h>
#include <pspaudiolib.h>
#include <pspaudio.h>

#include "Interface/ConfigOptions.h"
#include "Core/CPU.h"
#include "Core/Interrupt.h"
#include "Core/Memory.h"
#include "Core/ROM.h"
#include "Core/RSP_HLE.h"
#include "Debug/DBGConsole.h"
#include "HLEAudio/HLEAudioInternal.h"
#include "HLEAudio/AudioBuffer.h"
#include "HLEAudio/AudioPlugin.h"
// #include "SysPSP/Utility/JobManager.h"
#include "SysPSP/Utility/CacheUtil.h"
// #include "SysPSP/Utility/JobManager.h"
#include "Utility/FramerateLimiter.h"
#include "System/Thread/Thread.h"

#ifdef DAEDALUS_PSP_USE_ME

#include "SysPSP/PRX/MediaEngine/me.h"
#include "SysPSP/Utility/ModulePSP.h"

bool gLoadedMediaEnginePRX {false};

volatile me_struct *mei;

// Runs on the Media Engine: the probe task and the audio task.
static int MEProbeTask(int param) { return param + 1; }
static int MEAudioTask(int) { Audio_Ucode(); return 0; }

// The ME may not run at all (PPSSPP does not emulate it; a failed reset). Give it 100ms to
// run a trivial task, otherwise audio stays on the main CPU.
static bool ProbeMediaEngine()
{
	sceKernelDcacheWritebackInvalidateAll();
	if (BeginME(mei, (int)&MEProbeTask, 41, -1, NULL, -1, NULL) < 0)
		return false;
	for (int i = 0; i < 100 && !CheckME(mei); ++i)
		sceKernelDelayThread(1000);
	return CheckME(mei) && mei->result == 42;
}

#ifdef DAEDALUS_AUTOLOAD
// Test harness: Media Engine state and number of audio tasks it ran (logged by main.cpp)
const char * gAutoloadMEState = "not initialised";
u32 gAutoloadMETasks = 0;
#endif

bool InitialiseMediaEngine()
{
	if ( gLoadedMediaEnginePRX == false)
	{
		if( CModule::Load("Plugins/mediaengine.prx") < 0 )
		{
#ifdef DAEDALUS_AUTOLOAD
			gAutoloadMEState = "prx load failed";
#endif
			return false;
		}

		mei = (volatile struct me_struct *)malloc_64(sizeof(struct me_struct));
		mei = (volatile struct me_struct *)(make_uncached_ptr(mei));
		sceKernelDcacheWritebackInvalidateAll();

		if (!AudioME_SectionIsolated())
		{
			printf("Audio state not cache-line isolated: Media Engine not used\n");
#ifdef DAEDALUS_AUTOLOAD
			gAutoloadMEState = "section not isolated";
#endif
			return false;
		}
		if (InitME(mei) == 0 && ProbeMediaEngine())
		{
			gLoadedMediaEnginePRX = true;
#ifdef DAEDALUS_AUTOLOAD
			gAutoloadMEState = "running";
#endif
			return true;
		}
		// The ME did not run the probe task: leave it in reset, audio stays on the main CPU.
		KillME(mei);
#ifdef DAEDALUS_AUTOLOAD
		gAutoloadMEState = "probe failed";
#endif
		#ifdef DAEDALUS_DEBUG_CONSOLE
		printf(" Couldn't initialize MediaEngine Instance\n");
		#endif
		return false;
	}
	else
	{
		printf("Media Engine already Initialised\n");
		return true;
	}
}

#endif

#define RSP_AUDIO_INTR_CYCLES     1
extern u32 gSoundSync;

static const u32	kOutputFrequency = 44100;
static const u32	MAX_OUTPUT_FREQUENCY = kOutputFrequency * 4;


static bool audio_open = false;


// Large kAudioBufferSize creates huge delay on sound //Corn
static const u32	kAudioBufferSize = 1024 * 2; // OSX uses a circular buffer length, 1024 * 1024


class AudioPluginPSP : public CAudioPlugin
{
public:

 AudioPluginPSP();
	virtual ~AudioPluginPSP();
	virtual bool			StartEmulation();
	virtual void			StopEmulation();

	virtual void			DacrateChanged( int system_type );
	virtual void			LenChanged();
	virtual u32				ReadLength() {return 0;}
	virtual EProcessResult	ProcessAList();
	virtual bool			IsTaskRunning();
	virtual void			FinishTask();

	//virtual void SetFrequency(u32 frequency);
	virtual void AddBuffer( u8 * start, u32 length);
	virtual void FillBuffer( Sample * buffer, u32 num_samples);

	virtual void StopAudio();
	virtual void StartAudio();

public:
  CAudioBuffer *		mAudioBufferUncached;

private:
	CAudioBuffer * mAudioBuffer;
	bool mTaskOnME = false;
	u32 mTaskStartUs = 0;
	bool mKeepRunning;
	bool mExitAudioThread;
	u32 mFrequency;
	s32 mAudioThread;
	s32 mSemaphore;
//	u32 mBufferLenMs;
};

static AudioPluginPSP * ac;

void AudioPluginPSP::FillBuffer(Sample * buffer, u32 num_samples)
{
	sceKernelWaitSema( mSemaphore, 1, nullptr );

	mAudioBufferUncached->Drain( buffer, num_samples );

	sceKernelSignalSema( mSemaphore, 1 );
}


EAudioPluginMode gAudioPluginEnabled( APM_DISABLED );


AudioPluginPSP::AudioPluginPSP()
:mKeepRunning (false)
//: mAudioBuffer( kAudioBufferSize )
, mFrequency( 44100 )
,	mSemaphore( sceKernelCreateSema( "AudioPluginPSP", 0, 1, 1, nullptr ) )
//, mAudioThread ( kInvalidThreadHandle )
//, mKeepRunning( false )
//, mBufferLenMs ( 0 )
{
	// Allocate audio buffer with malloc_64 to avoid cached/uncached aliasing
	void * mem = malloc_64( sizeof( CAudioBuffer ) );
	mAudioBuffer = new( mem ) CAudioBuffer( kAudioBufferSize );
  mAudioBufferUncached = (CAudioBuffer*)make_uncached_ptr(mem);
	// Ideally we could just invalidate this range?
	dcache_wbinv_range_unaligned( mAudioBuffer, mAudioBuffer+sizeof( CAudioBuffer ) );

	#ifdef DAEDALUS_PSP_USE_ME
	InitialiseMediaEngine();
	#endif
}

AudioPluginPSP::~AudioPluginPSP( )
{
	mAudioBuffer->~CAudioBuffer();
  free(mAudioBuffer);
  sceKernelDeleteSema(mSemaphore);
  pspAudioEnd();
}

bool		AudioPluginPSP::StartEmulation()
{
	return true;
}


void	AudioPluginPSP::StopEmulation()
{
    FinishTask();
    Audio_Reset();
  	StopAudio();
    sceKernelDeleteSema(mSemaphore);
    pspAudioEndPre();
    sceKernelDelayThread(100000);
    pspAudioEnd();


}

void	AudioPluginPSP::DacrateChanged( int system_type )
{
u32 clock = (system_type == ST_NTSC) ? VI_NTSC_CLOCK : VI_PAL_CLOCK;
u32 dacrate = Memory_AI_GetRegister(AI_DACRATE_REG);
u32 frequency = clock / (dacrate + 1);

#ifdef DAEDALUS_DEBUG_CONSOLE
DBGConsole_Msg(0, "Audio frequency: %d", frequency);
#endif
mFrequency = frequency;
}


void	AudioPluginPSP::LenChanged()
{
	if( gAudioPluginEnabled > APM_DISABLED )
	{
		u32 address = Memory_AI_GetRegister(AI_DRAM_ADDR_REG) & 0xFFFFFF;
		u32	length = Memory_AI_GetRegister(AI_LEN_REG);

		AddBuffer( g_pu8RamBase + address, length );
	}
	else
	{
		StopAudio();
	}
}


#ifdef DAEDALUS_PSP_USE_ME
// An audio task normally takes a few ms. If the ME has not finished after this long it has
// hung (it has no exception handler): stop using it, audio carries on on the main CPU.
static const u32 kMETaskTimeoutUs = 500 * 1000;
#endif

bool AudioPluginPSP::IsTaskRunning()
{
#ifdef DAEDALUS_PSP_USE_ME
	if (!mTaskOnME || CheckME(mei))
		return false;
	if (sceKernelGetSystemTimeLow() - mTaskStartUs < kMETaskTimeoutUs)
		return true;
	KillME(mei);
	gLoadedMediaEnginePRX = false;
#ifdef DAEDALUS_AUTOLOAD
	gAutoloadMEState = "task timed out";
#endif
	return false;
#else
	return false;
#endif
}

void AudioPluginPSP::FinishTask()
{
#ifdef DAEDALUS_PSP_USE_ME
	if (!mTaskOnME)
		return;
	while (IsTaskRunning())
		;
	mTaskOnME = false;
	// The ME wrote RDRAM uncached and wrote its cache back: drop stale lines here.
	sceKernelDcacheWritebackInvalidateAll();
#endif
}

EProcessResult	AudioPluginPSP::ProcessAList()
{
	Memory_SP_SetRegisterBits(SP_STATUS_REG, SP_STATUS_HALT);

	EProcessResult	result = PR_NOT_STARTED;

	switch( gAudioPluginEnabled )
	{
		case APM_DISABLED:
			result = PR_COMPLETED;
			break;
		case APM_ENABLED_ASYNC:
#ifdef DAEDALUS_PSP_USE_ME
			if (gLoadedMediaEnginePRX)
			{
				// Run the task on the Media Engine; the RSP reports it done once the ME has
				// finished (RSP_HLE_SPEvent -> IsTaskRunning/FinishTask), like the real RSP
				// running alongside the CPU. The ME reads and writes RDRAM uncached, its own
				// state lives in the audiome section (HLEAudio/AudioMEShared.h).
				if (mTaskOnME)
					FinishTask();		// shouldn't happen: the RSP was restarted while busy
				gAudioRdram = (u8 *)make_uncached_ptr(g_pu8RamBase);
				sceKernelDcacheWritebackAll();	// alist, samples and audio state for the ME
				if (BeginME(mei, (int)&MEAudioTask, 0, -1, NULL, -1, NULL) == 0)
				{
#ifdef DAEDALUS_AUTOLOAD
					++gAutoloadMETasks;
#endif
					mTaskOnME = true;
					mTaskStartUs = sceKernelGetSystemTimeLow();
					result = PR_STARTED;
					break;
				}
			}
#endif
			gAudioRdram = g_pu8RamBase;
			Audio_Ucode();
			result = PR_COMPLETED;
			break;
		case APM_ENABLED_SYNC:
			gAudioRdram = g_pu8RamBase;
			Audio_Ucode();
			result = PR_COMPLETED;
			break;
	}

	return result;
}


void audioCallback( void * buf, unsigned int length, void * userdata )
{
	AudioPluginPSP * ac( reinterpret_cast< AudioPluginPSP * >( userdata ) );

	ac->FillBuffer( reinterpret_cast< Sample * >( buf ), length );
}


void AudioPluginPSP::StartAudio()
{
	if (mKeepRunning)
		return;

	mKeepRunning = true;

	ac = this;


pspAudioInit();
pspAudioSetChannelCallback( 0, audioCallback, this );

	// Everything OK
	audio_open = true;
}

#ifdef DAEDALUS_AUTOLOAD
// Test harness: hash of every AI buffer the game plays (logged by main.cpp)
u32 gAutoloadAIHash = 2166136261u;
u32 gAutoloadAIBytes = 0;
#endif

void AudioPluginPSP::AddBuffer( u8 *start, u32 length )
{
	if (length == 0)
		return;
#ifdef DAEDALUS_AUTOLOAD
	for (u32 i = 0; i < length; ++i)
		gAutoloadAIHash = (gAutoloadAIHash ^ start[i]) * 16777619u;
	gAutoloadAIBytes += length;
#endif

	if (!mKeepRunning)
		StartAudio();

	u32 num_samples = length / sizeof( Sample );

	switch( gAudioPluginEnabled )
	{
	case APM_DISABLED:
		break;

	case APM_ENABLED_ASYNC:
		{

			mAudioBufferUncached->AddSamples( reinterpret_cast< const Sample * >( start ), num_samples, mFrequency, kOutputFrequency );
		
		}
		break;

	case APM_ENABLED_SYNC:
		{
			mAudioBufferUncached->AddSamples( reinterpret_cast< const Sample * >( start ), num_samples, mFrequency, kOutputFrequency );
		}
		break;
	}

	/*
	u32 remaining_samples = mAudioBuffer.GetNumBufferedSamples();
	mBufferLenMs = (1000 * remaining_samples) / kOutputFrequency);
	float ms = (float) num_samples * 1000.f / (float)mFrequency;
	#ifdef DAEDALUS_DEBUG_CONSOLE
	DPF_AUDIO("Queuing %d samples @%dHz - %.2fms - bufferlen now %d\n", num_samples, mFrequency, ms, mBufferLenMs);
	#endif
	*/
}

void AudioPluginPSP::StopAudio()
{
	if (!mKeepRunning)
		return;

	mKeepRunning = false;

	audio_open = false;
}

std::unique_ptr<CAudioPlugin> CreateAudioPlugin()
{
	return std::make_unique<AudioPluginPSP>();
}