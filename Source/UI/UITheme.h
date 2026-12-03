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

// Shared look for every menu screen: a fixed header with tabs, a footer with
// button hints, a full-width selection band and an info line for descriptions.
// Everything is drawn with flat GU sprites/lines and intraFont, no textures.

#ifndef UI_UITHEME_H_
#define UI_UITHEME_H_

#include <memory>
#include <string>

#include "Base/Types.h"
#include "Graphics/ColourValue.h"
#include "UI/Menu.h"

class CUIContext;
class CNativeTexture;

namespace UITheme
{
	// Layout (PSP pixels; scaled by `multipler` on other platforms)
	constexpr s32 kHeaderH		= 24 * multipler;
	constexpr s32 kFooterH		= 18 * multipler;
	constexpr s32 kFooterTop	= SCREEN_HEIGHT - kFooterH;
	constexpr s32 kInfoH		= 38 * multipler;							// description box above the footer
	constexpr s32 kInfoTop		= kFooterTop - kInfoH;
	constexpr s32 kContentTop	= kHeaderH + 4 * multipler;
	constexpr s32 kRowH			= 17 * multipler;
	constexpr s32 kMarginX		= 12 * multipler;
	constexpr s32 kBandEdgeW	= 3 * multipler;
	constexpr float kSmallScale	= 0.75f;									// footer hints / info text
	// Right-hand preview/info panel used by the ROM list and savestate list
	constexpr s32 kPanelW		= 164 * multipler;
	constexpr s32 kPanelX		= SCREEN_WIDTH - kMarginX - kPanelW;
	constexpr s32 kPanelImageH	= kPanelW * 3 / 4;							// N64 previews are 4:3
	constexpr s32 kListRight	= kPanelX - 14 * multipler;					// right edge of a list next to the panel

	// Palette (dark, near-monochrome; one accent colour picked by the "GUI Color" setting)
	c32 Background();
	c32 Bar();
	c32 Rule();
	c32 Text();
	c32 TextDim();
	c32 TextDisabled();
	c32 TextSelected();
	c32 Value();
	c32 Accent();
	c32 AccentBand();			// translucent accent for the selection band

	enum EGlyph
	{
		G_NONE = 0,
		G_CROSS,
		G_CIRCLE,
		G_SQUARE,
		G_TRIANGLE,
		G_DPAD_LR,
		G_DPAD_UD,
		G_LR,
		G_START,
		G_SELECT,
		G_HOME,
	};

	struct Hint
	{
		EGlyph			glyph;
		const char *	label;
	};

	// Full screen pieces
	void	DrawBackground( CUIContext * ctx );
	// Tab strip on the left, status text (battery/clock) on the right. `active` < 0 for none.
	// `enabled` may be null (all tabs enabled).
	void	DrawTabHeader( CUIContext * ctx, const char * const * tabs, const bool * enabled, u32 num_tabs, s32 active );
	// Plain title header for sub screens, with optional subtitle on the right (e.g. rom name).
	void	DrawTitleHeader( CUIContext * ctx, const char * title, const char * subtitle );
	void	DrawFooter( CUIContext * ctx, const Hint * hints, u32 num_hints );
	// Description box above the footer, word-wrapped (up to three lines, clipped).
	void	DrawInfo( CUIContext * ctx, const std::string & text );

	// Pieces used by lists
	void	DrawSelectionBand( CUIContext * ctx, s32 x, s32 y, s32 w, s32 h );
	// Preview box: draws the texture if given, otherwise a placeholder with `empty_text`.
	void	DrawPreviewBox( CUIContext * ctx, const std::shared_ptr<CNativeTexture> & texture, u8 alpha, const char * empty_text );
	void	DrawScrollbar( CUIContext * ctx, s32 x, s32 y, s32 h, u32 first, u32 visible, u32 total );
	s32		DrawGlyph( CUIContext * ctx, EGlyph glyph, s32 x, s32 centre_y );		// returns width used

	// Fills `buf` with e.g. "87%  12:04" (or "Charging  12:04").
	void	GetStatusText( char * buf, u32 size );

	// Index of the first row to show so that `selected` stays in view with one row of context.
	u32		ScrollFirst( u32 selected, u32 current_first, u32 visible, u32 total );
}

#endif // UI_UITHEME_H_
