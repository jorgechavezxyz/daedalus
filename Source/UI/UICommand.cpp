/*
Copyright (C) 2007 StrmnNrmn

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
#include "DrawTextUtilities.h"
#include "UICommand.h"
#include "UIContext.h"
#include "UITheme.h"

#include <algorithm>


u32		CUICommand::GetHeight( CUIContext * context [[maybe_unused]] ) const
{
	return UITheme::kRowH;
}

void	CUICommand::Draw( CUIContext * context, s32 min_x, s32 max_x, EAlignType halign [[maybe_unused]], s32 y, bool selected ) const
{
	// Commands are always left-aligned like settings rows, for one consistent list style.
	if( selected && IsSelectable() )
	{
		UITheme::DrawSelectionBand( context, 0, y, std::min<s32>( SCREEN_WIDTH, max_x + UITheme::kMarginX ), UITheme::kRowH );
	}

	const c32 colour = !IsSelectable() ? UITheme::TextDim() :
					   selected ? UITheme::TextSelected() : UITheme::Text();

	const s32 baseline = y + UITheme::kRowH - 5 * multipler;
	context->DrawText( min_x, baseline, mName, colour );
	if( selected && IsSelectable() )
	{
		context->DrawTextAlign( min_x, max_x, AT_RIGHT, baseline, ">", UITheme::Accent() );
	}
}
