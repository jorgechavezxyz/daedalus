/*
Copyright (C) 2026 DaedalusX64 Team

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

#include <cstdio>
#include <cstring>

#include "Interface/Preferences.h"
#include "Graphics/NativeTexture.h"
#include "UI/UIContext.h"
#include "UI/UITheme.h"

namespace UITheme
{

c32 Background()	{ return c32( 0x10, 0x11, 0x14 ); }
c32 Bar()			{ return c32( 0x1c, 0x1e, 0x23 ); }
c32 Rule()			{ return c32( 0x34, 0x37, 0x3e ); }
c32 Text()			{ return c32( 0xc8, 0xcb, 0xd0 ); }
c32 TextDim()		{ return c32( 0x80, 0x84, 0x8c ); }
c32 TextDisabled()	{ return c32( 0x5a, 0x5d, 0x64 ); }
c32 TextSelected()	{ return c32( 0xff, 0xff, 0xff ); }
c32 Value()			{ return c32( 0xe8, 0xea, 0xee ); }

// The old "GUI Color" setting used to flood the whole background; it now picks the accent.
c32 Accent()
{
	switch( gGlobalPreferences.GuiColor )
	{
	case RED:		return c32( 0xe0, 0x50, 0x50 );
	case GREEN:		return c32( 0x4c, 0xc0, 0x6a );
	case MAGENTA:	return c32( 0xd0, 0x5a, 0xc8 );
	case BLUE:		return c32( 0x4a, 0x7c, 0xf0 );
	case TURQUOISE:	return c32( 0x2f, 0xc4, 0xc0 );
	case ORANGE:	return c32( 0xf0, 0x90, 0x30 );
	case PURPLE:	return c32( 0x8f, 0x70, 0xf0 );
	case GREY:		return c32( 0xa0, 0xa4, 0xac );
	case BLACK:
	default:		return c32( 0x3c, 0x9c, 0xf0 );		// default: calm blue
	}
}

c32 AccentBand()
{
	c32 a = Accent();
	return c32( a.GetR(), a.GetG(), a.GetB(), 0x38 );
}


void DrawBackground( CUIContext * ctx )
{
	ctx->ClearBackground( Background() );
}


static void DrawStatus( CUIContext * ctx )
{
	char status[ 48 ];
	GetStatusText( status, sizeof( status ) );
	const s32 baseline = kHeaderH / 2 + 5 * multipler;
	ctx->SetFontStyle( CUIContext::FS_REGULAR );
	ctx->DrawTextScale( SCREEN_WIDTH - kMarginX - s32( ctx->GetTextWidth( status ) * kSmallScale ), baseline, kSmallScale, status, TextDim() );
}


void DrawTabHeader( CUIContext * ctx, const char * const * tabs, const bool * enabled, u32 num_tabs, s32 active )
{
	ctx->DrawRect( 0, 0, SCREEN_WIDTH, kHeaderH, Bar() );
	ctx->DrawRect( 0, kHeaderH, SCREEN_WIDTH, 1, Rule() );

	ctx->SetFontStyle( CUIContext::FS_REGULAR );
	const s32 baseline = kHeaderH / 2 + 6 * multipler;
	const s32 gap = 16 * multipler;
	s32 x = kMarginX;

	for( u32 i = 0; i < num_tabs; ++i )
	{
		const bool is_enabled = enabled == nullptr || enabled[ i ];
		const bool is_active = s32( i ) == active;
		const s32 w = ctx->GetTextWidth( tabs[ i ] );
		c32 colour = is_active ? TextSelected() : (is_enabled ? TextDim() : TextDisabled());
		ctx->DrawText( x, baseline, tabs[ i ], colour );
		if( is_active )
		{
			ctx->DrawRect( x - 2 * multipler, kHeaderH - 2 * multipler, w + 4 * multipler, 2 * multipler, Accent() );
		}
		x += w + gap;
	}

	DrawStatus( ctx );
}


void DrawTitleHeader( CUIContext * ctx, const char * title, const char * subtitle )
{
	ctx->DrawRect( 0, 0, SCREEN_WIDTH, kHeaderH, Bar() );
	ctx->DrawRect( 0, kHeaderH, SCREEN_WIDTH, 1, Rule() );
	ctx->DrawRect( 0, 0, kBandEdgeW, kHeaderH, Accent() );

	ctx->SetFontStyle( CUIContext::FS_REGULAR );
	const s32 baseline = kHeaderH / 2 + 6 * multipler;
	const s32 title_w = ctx->GetTextWidth( title );
	ctx->DrawText( kMarginX, baseline, title, TextSelected() );

	if( subtitle != nullptr && subtitle[ 0 ] != '\0' )
	{
		// Right-aligned, small; clipped on the left by the title if it is very long
		const s32 sub_w = s32( ctx->GetTextWidth( subtitle ) * kSmallScale );
		s32 sx = SCREEN_WIDTH - kMarginX - sub_w;
		const s32 min_x = kMarginX + title_w + 12 * multipler;
		if( sx < min_x ) sx = min_x;
		ctx->DrawTextScale( sx, baseline - 1, kSmallScale, subtitle, TextDim() );
	}
}


//
// Button glyphs, drawn with lines so no texture is needed
//
static void DrawPolyRing( CUIContext * ctx, s32 cx, s32 cy, s32 r, c32 colour )
{
	// 12-gon approximation; coordinates precomputed for unit radius * 100
	static const s16 kCos[ 13 ] = { 100, 87, 50, 0, -50, -87, -100, -87, -50, 0, 50, 87, 100 };
	static const s16 kSin[ 13 ] = { 0, 50, 87, 100, 87, 50, 0, -50, -87, -100, -87, -50, 0 };
	for( u32 i = 0; i < 12; ++i )
	{
		ctx->DrawLine( cx + kCos[ i ] * r / 100, cy + kSin[ i ] * r / 100,
					   cx + kCos[ i + 1 ] * r / 100, cy + kSin[ i + 1 ] * r / 100, colour );
	}
}

static s32 DrawChip( CUIContext * ctx, const char * text, s32 x, s32 centre_y )
{
	const s32 h = 11 * multipler;
	const s32 w = s32( ctx->GetTextWidth( text ) * 0.6f ) + 6 * multipler;
	const s32 top = centre_y - h / 2;
	ctx->DrawRect( x, top, w, h, Rule() );
	ctx->DrawTextScale( x + 3 * multipler, centre_y + 4 * multipler, 0.6f, text, Value() );
	return w;
}

s32 DrawGlyph( CUIContext * ctx, EGlyph glyph, s32 x, s32 cy )
{
	const s32 r = 5 * multipler;
	const s32 cx = x + r;
	switch( glyph )
	{
	case G_CROSS:
	{
		const c32 col( 0x7c, 0xb2, 0xf8 );
		ctx->DrawLine( cx - 4, cy - 4, cx + 5, cy + 5, col );
		ctx->DrawLine( cx - 4, cy + 4, cx + 5, cy - 5, col );
		ctx->DrawLine( cx - 3, cy - 4, cx + 5, cy + 4, col );		// second pass to thicken
		ctx->DrawLine( cx - 3, cy + 4, cx + 5, cy - 4, col );
		return 2 * r;
	}
	case G_CIRCLE:
	{
		const c32 col( 0xf0, 0x6c, 0x6c );
		DrawPolyRing( ctx, cx, cy, r, col );
		DrawPolyRing( ctx, cx, cy, r - 1, col );
		return 2 * r;
	}
	case G_SQUARE:
	{
		const c32 col( 0xe8, 0x8c, 0xd8 );
		const s32 s = r - 1;
		ctx->DrawRect( cx - s, cy - s, 2 * s, 2, col );
		ctx->DrawRect( cx - s, cy + s - 2, 2 * s, 2, col );
		ctx->DrawRect( cx - s, cy - s, 2, 2 * s, col );
		ctx->DrawRect( cx + s - 2, cy - s, 2, 2 * s, col );
		return 2 * r;
	}
	case G_TRIANGLE:
	{
		const c32 col( 0x5c, 0xd0, 0xa8 );
		for( s32 t = 0; t < 2; ++t )
		{
			ctx->DrawLine( cx, cy - r + t, cx - r + t, cy + r - 1 - t, col );
			ctx->DrawLine( cx - r + t, cy + r - 1 - t, cx + r - t, cy + r - 1 - t, col );
			ctx->DrawLine( cx + r - t, cy + r - 1 - t, cx, cy - r + t, col );
		}
		return 2 * r;
	}
	case G_DPAD_LR:		return DrawChip( ctx, "< >", x, cy );
	case G_DPAD_UD:		return DrawChip( ctx, "UP/DN", x, cy );
	case G_LR:			return DrawChip( ctx, "L/R", x, cy );
	case G_START:		return DrawChip( ctx, "START", x, cy );
	case G_SELECT:		return DrawChip( ctx, "SELECT", x, cy );
	case G_HOME:		return DrawChip( ctx, "HOME", x, cy );
	case G_NONE:
	default:
		return 0;
	}
}


void DrawFooter( CUIContext * ctx, const Hint * hints, u32 num_hints )
{
	ctx->DrawRect( 0, kFooterTop, SCREEN_WIDTH, 1, Rule() );
	ctx->DrawRect( 0, kFooterTop + 1, SCREEN_WIDTH, kFooterH - 1, Bar() );

	ctx->SetFontStyle( CUIContext::FS_REGULAR );
	const s32 cy = kFooterTop + kFooterH / 2;
	s32 x = kMarginX;
	for( u32 i = 0; i < num_hints; ++i )
	{
		x += DrawGlyph( ctx, hints[ i ].glyph, x, cy );
		x += 4 * multipler;
		x += ctx->DrawTextScale( x, cy + 4 * multipler, kSmallScale, hints[ i ].label, Text() );
		x += 14 * multipler;
	}
}


void DrawInfo( CUIContext * ctx, const std::string & text )
{
	ctx->DrawRect( kMarginX, kInfoTop, SCREEN_WIDTH - 2 * kMarginX, 1, Rule() );
	if( text.empty() )
		return;
	ctx->SetFontStyle( CUIContext::FS_REGULAR );
#ifdef DAEDALUS_PSP
	sceGuEnable( GU_SCISSOR_TEST );
	sceGuScissor( 0, kInfoTop + 1, SCREEN_WIDTH, kFooterTop );
#endif
	ctx->DrawTextArea( kMarginX, kInfoTop + 2 * multipler, SCREEN_WIDTH - 2 * kMarginX, kInfoH - 4 * multipler, text, TextDim(), VA_TOP );
#ifdef DAEDALUS_PSP
	sceGuScissor( 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT );
#endif
}


void DrawSelectionBand( CUIContext * ctx, s32 x, s32 y, s32 w, s32 h )
{
	ctx->DrawRect( x, y, w, h, AccentBand() );
	ctx->DrawRect( x, y, kBandEdgeW, h, Accent() );
}


void DrawPreviewBox( CUIContext * ctx, const std::shared_ptr<CNativeTexture> & texture, u8 alpha, const char * empty_text )
{
	const s32 x = kPanelX;
	const s32 y = kContentTop;
	ctx->DrawRect( x - 1, y - 1, kPanelW + 2, kPanelImageH + 2, Rule() );
	ctx->DrawRect( x, y, kPanelW, kPanelImageH, Bar() );
	if( texture != nullptr )
	{
		ctx->RenderTexture( texture, glm::vec2( f32( x ), f32( y ) ), glm::vec2( f32( kPanelW ), f32( kPanelImageH ) ), c32( 255, 255, 255, alpha ) );
	}
	else if( empty_text != nullptr )
	{
		ctx->SetFontStyle( CUIContext::FS_REGULAR );
		const s32 w = s32( ctx->GetTextWidth( empty_text ) * kSmallScale );
		ctx->DrawTextScale( x + (kPanelW - w) / 2, y + kPanelImageH / 2 + 4 * multipler, kSmallScale, empty_text, TextDisabled() );
	}
}


void DrawScrollbar( CUIContext * ctx, s32 x, s32 y, s32 h, u32 first, u32 visible, u32 total )
{
	if( total <= visible || total == 0 )
		return;
	ctx->DrawRect( x, y, 2 * multipler, h, Rule() );
	s32 thumb_h = h * s32( visible ) / s32( total );
	if( thumb_h < 8 * multipler ) thumb_h = 8 * multipler;
	const s32 range = h - thumb_h;
	const s32 max_first = s32( total - visible );
	const s32 thumb_y = y + (max_first > 0 ? range * s32( first ) / max_first : 0);
	ctx->DrawRect( x, thumb_y, 2 * multipler, thumb_h, Accent() );
}


void GetStatusText( char * buf, u32 size )
{
	buf[ 0 ] = '\0';
#ifdef DAEDALUS_PSP
	char battery[ 24 ] = "";
	if( scePowerIsBatteryCharging() )
	{
		snprintf( battery, sizeof( battery ), "Charging" );
	}
	else
	{
		const s32 pct = scePowerGetBatteryLifePercent();
		if( pct >= 0 )
		{
			const s32 mins = scePowerGetBatteryLifeTime();
			if( mins > 0 )
				snprintf( battery, sizeof( battery ), "%d%%  %dh%02dm", pct, mins / 60, mins % 60 );
			else
				snprintf( battery, sizeof( battery ), "%d%%", pct );
		}
	}

	ScePspDateTime now;
	if( sceRtcGetCurrentClockLocalTime( &now ) == 0 )
		snprintf( buf, size, "%s   %02d:%02d", battery, now.hour, now.minute );
	else
		snprintf( buf, size, "%s", battery );
#endif
}


u32 ScrollFirst( u32 selected, u32 first, u32 visible, u32 total )
{
	if( total <= visible )
		return 0;
	// Keep one row of context above and below the selection where possible
	const u32 margin = visible > 4 ? 1 : 0;
	if( selected < first + margin )
		first = selected > margin ? selected - margin : 0;
	else if( selected + margin >= first + visible )
		first = selected + margin + 1 - visible;
	if( first > total - visible )
		first = total - visible;
	return first;
}

} // namespace UITheme
