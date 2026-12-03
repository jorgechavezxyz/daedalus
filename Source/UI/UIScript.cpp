// Test-only aid, see UIScript.h. Compiled to nothing unless DAEDALUS_UI_SCRIPT is defined.
#include "Base/Types.h"
#include "UI/UIScript.h"

#if defined( DAEDALUS_UI_SCRIPT ) && defined( DAEDALUS_PSP )

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <string>

#include <pspctrl.h>
#include <pspdisplay.h>
#include <pspgu.h>
#include <pspkernel.h>

namespace
{
	struct SLine { u32 from, to, buttons; bool shot, done; std::string name; };
	std::vector<SLine>	gLines;
	bool				gLoaded = false;
	bool				gActive = false;
	u32					gStartVcount = 0;

	void Load()
	{
		gLoaded = true;
		gStartVcount = sceDisplayGetVcount();
		FILE * f = fopen( "ui_script.txt", "r" );
		if( !f ) return;
		gActive = true;
		if( FILE * lf = fopen( "ui_script.log", "w" ) ) { fprintf( lf, "loaded at vcount %u\n", gStartVcount ); fclose( lf ); }
		char line[ 256 ];
		while( fgets( line, sizeof( line ), f ) )
		{
			SLine l = {};
			char * tok = strtok( line, " \t\r\n" );
			if( !tok || tok[ 0 ] == '#' ) continue;
			l.from = l.to = strtoul( tok, nullptr, 10 );
			while( ( tok = strtok( nullptr, " \t\r\n" ) ) )
			{
				static const struct { const char * name; u32 mask; } names[] = {
					{ "UP", PSP_CTRL_UP }, { "DOWN", PSP_CTRL_DOWN }, { "LEFT", PSP_CTRL_LEFT }, { "RIGHT", PSP_CTRL_RIGHT },
					{ "CROSS", PSP_CTRL_CROSS }, { "CIRCLE", PSP_CTRL_CIRCLE }, { "SQUARE", PSP_CTRL_SQUARE },
					{ "TRIANGLE", PSP_CTRL_TRIANGLE }, { "L", PSP_CTRL_LTRIGGER }, { "R", PSP_CTRL_RTRIGGER },
					{ "START", PSP_CTRL_START }, { "SELECT", PSP_CTRL_SELECT } };
				bool known = false;
				for( const auto & n : names ) if( strcmp( tok, n.name ) == 0 ) { l.buttons |= n.mask; known = true; }
				if( known ) continue;
				if( strcmp( tok, "SHOT" ) == 0 )
				{
					l.shot = true;
					if( ( tok = strtok( nullptr, " \t\r\n" ) ) ) l.name = tok;
				}
				else if( tok[ 0 ] >= '0' && tok[ 0 ] <= '9' )
				{
					l.to = strtoul( tok, nullptr, 10 );
				}
			}
			gLines.push_back( l );
		}
		fclose( f );
	}

	u32 Now()
	{
		if( !gLoaded ) Load();
		return sceDisplayGetVcount() - gStartVcount;
	}

	void DumpDisplay( const std::string & name )
	{
		void * buffer = nullptr;
		int width = 0, format = 0;
		sceDisplayWaitVblankStart();
		sceDisplayGetFrameBuf( &buffer, &width, &format, PSP_DISPLAY_SETBUF_IMMEDIATE );
		if( FILE * lf = fopen( "ui_script.log", "a" ) ) { fprintf( lf, "shot %s buf=%p width=%d fmt=%d\n", name.c_str(), buffer, width, format ); fclose( lf ); }
		if( buffer == nullptr || width <= 0 || width > 512 ) return;

		const std::string filename = "ui_" + name + ".ppm";
		FILE * f = fopen( filename.c_str(), "wb" );
		if( !f ) { if( FILE * lf = fopen( "ui_script.log", "a" ) ) { fprintf( lf, "fopen failed\n" ); fclose( lf ); } return; }
		fprintf( f, "P6 480 272 255\n" );

		// Copy the displayed buffer to RAM with the GE in 16-row strips: emulators keep
		// rendered framebuffers on the host GPU and only write them back on a block transfer.
		const u32 bpp = format == PSP_DISPLAY_PIXEL_FORMAT_8888 ? 4 : 2;
		const u32 kStrip = 272;
		static u8 __attribute__((aligned(64))) strip[ 512 * kStrip * 4 ];
		static unsigned int __attribute__((aligned(16))) list[ 64 ];
		static u8 row[ 480 * 3 ];
		const u8 * src_base = static_cast< const u8 * >( buffer );

		for( u32 y0 = 0; y0 < 272; y0 += kStrip )
		{
			sceKernelDcacheWritebackInvalidateRange( strip, sizeof( strip ) );
			sceGuStart( GU_DIRECT, list );
			sceGuCopyImage( format, 0, 0, 480, kStrip, width, const_cast< u8 * >( src_base + y0 * width * bpp ), 0, 0, width, strip );
			sceGuTexSync();
			sceGuFinish();
			sceGuSync( 0, 0 );
			const u8 * vram = reinterpret_cast< const u8 * >( reinterpret_cast< u32 >( strip ) | 0x40000000 );	// uncached

			for( u32 y = 0; y < kStrip; ++y )
			{
				for( u32 x = 0; x < 480; ++x )
				{
					u8 r, g, b;
					if( bpp == 4 )
					{
						const u8 * p = vram + ( y * width + x ) * 4;
						r = p[ 0 ]; g = p[ 1 ]; b = p[ 2 ];
					}
					else
					{
						const u16 c = reinterpret_cast< const u16 * >( vram )[ y * width + x ];
						if( format == PSP_DISPLAY_PIXEL_FORMAT_565 )
						{
							r = u8( ( c & 0x1f ) << 3 ); g = u8( ( ( c >> 5 ) & 0x3f ) << 2 ); b = u8( ( ( c >> 11 ) & 0x1f ) << 3 );
						}
						else if( format == PSP_DISPLAY_PIXEL_FORMAT_5551 )
						{
							r = u8( ( c & 0x1f ) << 3 ); g = u8( ( ( c >> 5 ) & 0x1f ) << 3 ); b = u8( ( ( c >> 10 ) & 0x1f ) << 3 );
						}
						else
						{
							r = u8( ( c & 0xf ) << 4 ); g = u8( ( ( c >> 4 ) & 0xf ) << 4 ); b = u8( ( ( c >> 8 ) & 0xf ) << 4 );
						}
					}
					row[ x * 3 + 0 ] = r; row[ x * 3 + 1 ] = g; row[ x * 3 + 2 ] = b;
				}
				fwrite( row, 1, sizeof( row ), f );
			}
		}
		fclose( f );
	}
}

bool UIScript_Active()
{
	if( !gLoaded ) Load();
	return gActive;
}

u32 UIScript_Buttons( u32 buttons )
{
	const u32 now = Now();
	static u32 last_logged = 0;
	for( const SLine & l : gLines )
	{
		if( !l.shot && now >= l.from && now <= l.to )
		{
			buttons |= l.buttons;
			if( last_logged != l.from )
			{
				last_logged = l.from;
				if( FILE * f = fopen( "ui_script.log", "a" ) ) { fprintf( f, "vc=%u inject %08x\n", now, l.buttons ); fclose( f ); }
			}
		}
	}
	return buttons;
}

void UIScript_AfterPresent()
{
	const u32 now = Now();
	for( SLine & l : gLines )
	{
		if( l.shot && !l.done && now >= l.from )
		{
			l.done = true;
			DumpDisplay( l.name );
		}
	}
}

#endif
