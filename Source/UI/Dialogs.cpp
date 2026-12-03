/*
Copyright (C) 2011 Salvy6735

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
#include "Dialogs.h"
#include "UIContext.h"
#include "UITheme.h"
#include "UIScript.h"

#include "Graphics/ColourValue.h"
#include "DrawTextUtilities.h"

std::unique_ptr<CDialog> gShowDialog = std::make_unique<CDialog>();


CDialog::~CDialog() {}

bool CDialog::Render( CUIContext * p_context, const char* message, bool only_dialog )
{
	SceCtrlData pad;
	//
	//	Wait until all buttons are release before continuing
	//  We do this to avoid any undesirable button input that can be triggered or passed whithin the GUI.
	//
	do
	{
		sceCtrlPeekBufferPositive(&pad, 1);
		pad.Buttons = UIScript_Buttons( pad.Buttons );
	}
	while( (pad.Buttons & 0xffff) != 0 );

	// Draw the dialog into both buffers once, then just wait for input instead of
	// redrawing every frame.
	const s32 w = 300 * multipler;
	const s32 h = 64 * multipler;
	const s32 x = (SCREEN_WIDTH - w) / 2;
	const s32 y = (SCREEN_HEIGHT - h) / 2;

	for( u32 frame = 0; frame < 2; ++frame )
	{
		p_context->BeginRender();

		UITheme::DrawBackground( p_context );
		p_context->DrawRect( x - 1, y - 1, w + 2, h + 2, UITheme::Rule() );
		p_context->DrawRect( x, y, w, h, UITheme::Bar() );
		p_context->DrawRect( x, y, w, 2 * multipler, UITheme::Accent() );

		p_context->SetFontStyle( CUIContext::FS_REGULAR );
		p_context->DrawTextAlign( x, x + w, AT_CENTRE, y + 26 * multipler, message, UITheme::TextSelected() );

		const s32 cy = y + h - 16 * multipler;
		if( only_dialog )
		{
			p_context->DrawTextAlign( x, x + w, AT_CENTRE, cy + 4 * multipler, "Press any button to continue", UITheme::TextDim() );
		}
		else
		{
			s32 hx = x + w / 2 - 70 * multipler;
			hx += UITheme::DrawGlyph( p_context, UITheme::G_CROSS, hx, cy ) + 4 * multipler;
			hx += p_context->DrawText( hx, cy + 5 * multipler, "Confirm", UITheme::Text() ) + 24 * multipler;
			hx += UITheme::DrawGlyph( p_context, UITheme::G_CIRCLE, hx, cy ) + 4 * multipler;
			p_context->DrawText( hx, cy + 5 * multipler, "Cancel", UITheme::Text() );
		}

		p_context->EndRender();
	}

	UIScript_AfterPresent();
	for(;;)
	{
		sceCtrlPeekBufferPositive(&pad, 1);
		pad.Buttons = UIScript_Buttons( pad.Buttons );
		if( only_dialog && (pad.Buttons & 0xffff)!= 0 )	 // Mask off button
			return true;
		else if( !only_dialog && (pad.Buttons & PSP_CTRL_CROSS) )
			return true;
		else if( !only_dialog && (pad.Buttons & PSP_CTRL_CIRCLE) )
			return false;
#ifdef DAEDALUS_PSP
		sceDisplayWaitVblankStart();
#endif
	}
}

