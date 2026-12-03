/*
 * Resident Evil 2 video ucodes (movie decoding / scaling), from mupen64plus-rsp-hle re2.c
 *
 * Copyright (C) 2016 Gilles Siberlin
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301, USA.
 */

#include "Base/Types.h"
#include <cstdio>

#include "Core/Memory.h"
#include "Core/RDRam.h"
#include "Ultra/ultra_sptask.h"

// RDRAM accessors (RDRAM is stored as native-endian 32-bit words, up to 8MB)
static const u32 kRE2MemMask = 0x7FFFFF;
static inline u8 RE2_ReadU8( u32 address )
{
	return g_pu8RamBase[ ( address & kRE2MemMask ) ^ U8_TWIDDLE ];
}

static inline u32 RE2_ReadU32( u32 address )
{
	return *(const u32 *)( g_pu8RamBase + ( address & kRE2MemMask & ~3u ) );
}

static inline void RE2_WriteU16( u32 address, u16 value )
{
	*(u16 *)( g_pu8RamBase + ( ( address & kRE2MemMask & ~1u ) ^ U16_TWIDDLE ) ) = value;
}

static inline void RE2_WriteU32( u32 address, u32 value )
{
	*(u32 *)( g_pu8RamBase + ( address & kRE2MemMask & ~3u ) ) = value;
}

static inline s32 RE2_Saturate8( s32 x )
{
	return x < 0 ? 0 : ( x > 255 ? 255 : x );
}

void re2_resize_bilinear_task( OSTask * task )
{
	const u32 data_ptr = (u32)task->t.ucode_data;

	u32 src_addr = RE2_ReadU32( data_ptr );
	u32 dst_addr = RE2_ReadU32( data_ptr + 4 );
	const s32 dst_width = (s32)RE2_ReadU32( data_ptr + 8 );
	const s32 dst_height = (s32)RE2_ReadU32( data_ptr + 12 );
	const s32 x_ratio = (s32)RE2_ReadU32( data_ptr + 16 );
	const s32 y_ratio = (s32)RE2_ReadU32( data_ptr + 20 );
	const s32 src_offset = (s32)RE2_ReadU32( data_ptr + 36 );

	src_addr += ( src_offset >> 16 ) * ( 320 * 3 );
#ifdef DAEDALUS_AUTOLOAD
	// Test builds: dump the first few source frames (320x240 BGR) to re2_src<n>.ppm.
	extern bool gAutoloadRspLog;
	static u32 dumped = 0;
	const u32 dst_start = dst_addr;
	if( gAutoloadRspLog && dumped < 6 )
	{
		char name[32]; snprintf( name, sizeof(name), "re2_src%u.ppm", dumped );
		if( FILE * f = fopen( name, "wb" ) )
		{
			fprintf( f, "P6 320 240 255\n" );
			for( u32 i = 0; i < 320 * 240; ++i )
			{
				const u8 rgb[3] = { RE2_ReadU8( src_addr + i * 3 + 2 ), RE2_ReadU8( src_addr + i * 3 + 1 ), RE2_ReadU8( src_addr + i * 3 ) };
				fwrite( rgb, 1, 3, f );
			}
			fclose( f );
		}
		if( FILE * f = fopen( "autoload.log", "a" ) )
		{
			fprintf( f, "re2 resize src=%08x dst=%08x w=%d h=%d xr=%08x yr=%08x off=%08x\n", src_addr, dst_addr, dst_width, dst_height, x_ratio, y_ratio, src_offset );
			fclose( f );
		}
	}
#endif
	s64 y = 0;

	for( s32 i = 0; i < dst_height; i++ )
	{
		const s32 yr = (s32)( y >> 16 );
		const s64 y_diff = y - ( (s64)yr << 16 );
		const s64 one_min_y_diff = 65536 - y_diff;
		const s32 y_index = yr * 320;
		s64 x = 0;

		for( s32 j = 0; j < dst_width; j++ )
		{
			const s32 xr = (s32)( x >> 16 );
			const s64 x_diff = x - ( (s64)xr << 16 );
			const s64 one_min_x_diff = 65536 - x_diff;
			const u32 addr = src_addr + ( y_index + xr ) * 3;

			// Pixels are 3 bytes: blue, green, red
			const u32 p[4] = { addr, addr + 3, addr + 320 * 3, addr + 320 * 3 + 3 };
			s32 c[3];
			for( u32 k = 0; k < 3; ++k )
			{
				c[k] = (s32)( ( RE2_ReadU8( p[0] + k ) * one_min_x_diff * one_min_y_diff +
								RE2_ReadU8( p[1] + k ) * x_diff * one_min_y_diff +
								RE2_ReadU8( p[2] + k ) * y_diff * one_min_x_diff +
								RE2_ReadU8( p[3] + k ) * x_diff * y_diff ) >> 32 );
			}

			const u32 blue = ( c[0] >> 3 ) & 0x1f;
			const u32 green = ( c[1] >> 3 ) & 0x1f;
			const u32 red = ( c[2] >> 3 ) & 0x1f;
			RE2_WriteU16( dst_addr, (u16)( ( red << 11 ) | ( green << 6 ) | ( blue << 1 ) | 1 ) );
			dst_addr += 2;

			x += x_ratio;
		}
		y += y_ratio;
	}
#ifdef DAEDALUS_AUTOLOAD
	if( gAutoloadRspLog && dumped < 6 )
	{
		char name[32]; snprintf( name, sizeof(name), "re2_dst%u.ppm", dumped++ );
		if( FILE * f = fopen( name, "wb" ) )
		{
			fprintf( f, "P6 %d %d 255\n", dst_width, dst_height );
			for( s32 i = 0; i < dst_width * dst_height; ++i )
			{
				const u16 c = (u16)( ( RE2_ReadU8( dst_start + i * 2 ) << 8 ) | RE2_ReadU8( dst_start + i * 2 + 1 ) );
				const u8 rgb[3] = { (u8)( ( c >> 11 ) << 3 ), (u8)( ( ( c >> 6 ) & 31 ) << 3 ), (u8)( ( ( c >> 1 ) & 31 ) << 3 ) };
				fwrite( rgb, 1, 3, f );
			}
			fclose( f );
		}
	}
#endif
}

static u32 RE2_YCbCrToRGBA( u8 Y, u8 Cb, u8 Cr )
{
	// mupen64plus uses doubles; the same coefficients in 16.16 fixed point (the PSP has no
	// double-precision FPU)
	const s32 y = (s32)Y * 38155;				// 0.582199097
	const s32 cr = (s32)Cr - 128;
	const s32 cb = (s32)Cb - 128;
	const s32 r = RE2_Saturate8( ( y + 45941 * cr ) >> 16 );				// 0.701004028
	const s32 g = RE2_Saturate8( ( y - 23401 * cr - 11277 * cb ) >> 16 );	// 0.357070923, 0.172073364
	const s32 b = RE2_Saturate8( ( y + 58065 * cb ) >> 16 );				// 0.886001587

	return ( r << 24 ) | ( g << 16 ) | ( b << 8 );
}

void re2_decode_video_frame_task( OSTask * task )
{
	const u32 data_ptr = (u32)task->t.ucode_data;

	u32 pLuminance = RE2_ReadU32( data_ptr );
	u32 pCb = RE2_ReadU32( data_ptr + 4 );
	u32 pCr = RE2_ReadU32( data_ptr + 8 );
	u32 pDestination = RE2_ReadU32( data_ptr + 12 );
	const s32 nMovieWidth = (s32)RE2_ReadU32( data_ptr + 16 );
	const s32 nMovieHeight = (s32)RE2_ReadU32( data_ptr + 20 );
	const s32 nScreenDMAIncrement = (s32)RE2_ReadU32( data_ptr + 36 );

	for( s32 i = 0; i < nMovieHeight; i += 2 )
	{
		u32 pY_1st_row = pLuminance;
		u32 pY_2nd_row = pLuminance + nMovieWidth;
		u32 pDest_1st_row = pDestination;
		u32 pDest_2nd_row = pDestination + ( nScreenDMAIncrement >> 1 );

		for( s32 j = 0; j < nMovieWidth; j += 2 )
		{
			const u8 Cb = RE2_ReadU8( pCb++ );
			const u8 Cr = RE2_ReadU8( pCr++ );

			RE2_WriteU32( pDest_1st_row, RE2_YCbCrToRGBA( RE2_ReadU8( pY_1st_row++ ), Cb, Cr ) );	pDest_1st_row += 4;
			RE2_WriteU32( pDest_1st_row, RE2_YCbCrToRGBA( RE2_ReadU8( pY_1st_row++ ), Cb, Cr ) );	pDest_1st_row += 4;
			RE2_WriteU32( pDest_2nd_row, RE2_YCbCrToRGBA( RE2_ReadU8( pY_2nd_row++ ), Cb, Cr ) );	pDest_2nd_row += 4;
			RE2_WriteU32( pDest_2nd_row, RE2_YCbCrToRGBA( RE2_ReadU8( pY_2nd_row++ ), Cb, Cr ) );	pDest_2nd_row += 4;
		}

		pLuminance += ( nMovieWidth << 1 );
		pDestination += nScreenDMAIncrement;
	}
}

void re2_fill_video_double_buffer_task( OSTask * task )
{
	const u32 data_ptr = (u32)task->t.ucode_data;

	u32 pSrc = RE2_ReadU32( data_ptr );
	u32 pDest = RE2_ReadU32( data_ptr + 0x4 );
	const s32 width = (s32)( RE2_ReadU32( data_ptr + 0x8 ) >> 1 );
	const s32 height = (s32)( RE2_ReadU32( data_ptr + 0x10 ) << 1 );
	const s32 stride = (s32)( RE2_ReadU32( data_ptr + 0x1c ) >> 1 );

	for( s32 i = 0; i < height; i++ )
	{
		for( s32 j = 0; j < width; j += 4 )
		{
			const u32 pixel1 = RE2_ReadU32( pSrc + j );
			const u32 pixel2 = RE2_ReadU32( pDest + j );

			const u32 r = ( ( ( pixel1 >> 24 ) & 0xff ) + ( ( pixel2 >> 24 ) & 0xff ) ) >> 1;
			const u32 g = ( ( ( pixel1 >> 16 ) & 0xff ) + ( ( pixel2 >> 16 ) & 0xff ) ) >> 1;
			const u32 b = ( ( ( pixel1 >> 8 ) & 0xff ) + ( ( pixel2 >> 8 ) & 0xff ) ) >> 1;

			RE2_WriteU32( pDest + j, ( r << 24 ) | ( g << 16 ) | ( b << 8 ) );
		}
		pSrc += stride;
		pDest += stride;
	}
}
