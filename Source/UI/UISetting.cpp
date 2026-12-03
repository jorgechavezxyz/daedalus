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
#include "UISetting.h"
#include "UIContext.h"
#include "UITheme.h"

#include <algorithm>


CUISetting::CUISetting( const std::string name, const std::string description )
	:	mName( name )
	,	mDescription( description )
{}

u32		CUISetting::GetHeight( CUIContext * context [[maybe_unused]] ) const
{
	return UITheme::kRowH;
}

void	CUISetting::Draw( CUIContext * context, s32 min_x, s32 max_x, EAlignType halign [[maybe_unused]], s32 y, bool selected ) const
{
	const bool	read_only = IsReadOnly();
	const s32	baseline = y + UITheme::kRowH - 5 * multipler;

	if( selected )
	{
		UITheme::DrawSelectionBand( context, 0, y, std::min<s32>( SCREEN_WIDTH, max_x + UITheme::kMarginX ), UITheme::kRowH );
	}

	const c32 label_colour = read_only ? UITheme::TextDisabled() : (selected ? UITheme::TextSelected() : UITheme::Text());
	const c32 value_colour = read_only ? UITheme::TextDisabled() : (selected ? UITheme::TextSelected() : UITheme::TextDim());

	// Name on the left, value on the right. The selected value gets < > change arrows.
	context->DrawText( min_x, baseline, mName, label_colour );

	const char * setting_name = GetSettingName();
	if( selected && !read_only )
	{
		const s32 arrow_w = context->GetTextWidth( ">" );
		const s32 gap = 6 * multipler;
		const s32 value_w = context->GetTextWidth( setting_name );
		const s32 right = max_x;
		context->DrawText( right - arrow_w, baseline, ">", UITheme::Accent() );
		context->DrawText( right - arrow_w - gap - value_w, baseline, setting_name, value_colour );
		context->DrawText( right - arrow_w - gap - value_w - gap - arrow_w, baseline, "<", UITheme::Accent() );
	}
	else
	{
		context->DrawTextAlign( min_x, max_x, AT_RIGHT, baseline, setting_name, value_colour );
	}
}
