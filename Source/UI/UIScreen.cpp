/*
Copyright (C) 2006 StrmnNrmn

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

#include "Graphics/GraphicsContext.h"
#include "UIContext.h"
#include "UIScreen.h"
#include "UIScript.h"

#include "Utility/Timer.h"

CUIScreen::CUIScreen( CUIContext * p_context )
:	mpContext( p_context )
{}

CUIScreen::~CUIScreen() {}

namespace
{
	// D-pad auto-repeat (in frames at 60Hz): first repeat after ~300ms, then every ~83ms
	const u32	REPEAT_DELAY_FRAMES		= 18;
	const u32	REPEAT_RATE_FRAMES		= 5;
	const u32	REPEAT_MASK				= PSP_CTRL_UP | PSP_CTRL_DOWN | PSP_CTRL_LEFT | PSP_CTRL_RIGHT;

	// After any input, keep redrawing for a while so scroll/fade/preview loading can finish.
	// Otherwise only redraw about once a second (clock/battery in the header).
	const u32	REDRAW_AFTER_INPUT_FRAMES	= 90;
	const u32	IDLE_REDRAW_FRAMES			= 60;
}

void	CUIScreen::Run()
{
	#ifdef DAEDALUS_ENABLE_ASSERTS
	DAEDALUS_ASSERT( mpContext != NULL, "No context" );
	#endif

	SceCtrlData		pad;
	sceCtrlPeekBufferPositive(&pad, 1);
	pad.Buttons = UIScript_Buttons( pad.Buttons );

	static const s32	STICK_DEADZONE = 20;

	CTimer		timer;
	u32			held_frames = 0;
	u32			redraw_frames = REDRAW_AFTER_INPUT_FRAMES;
	u32			idle_frames = 0;

	while( !IsFinished() )
	{
		f32		elapsed_time = timer.GetElapsedSeconds();

		u32 old_buttons = pad.Buttons;
		sceCtrlPeekBufferPositive(&pad, 1);
		pad.Buttons = UIScript_Buttons( pad.Buttons );

		s32		stick_x = pad.Lx - 128;
		s32		stick_y = pad.Ly - 128;

		if(stick_x >= -STICK_DEADZONE && stick_x <= STICK_DEADZONE)
		{
			stick_x = 0;
		}
		if(stick_y >= -STICK_DEADZONE && stick_y <= STICK_DEADZONE)
		{
			stick_y = 0;
		}

		glm::vec2	stick;
		stick.x = static_cast<f32>(stick_x) / 128.0f;
		stick.y = static_cast<f32>(stick_y) / 128.0f;

		// Auto-repeat held d-pad directions by presenting them as freshly pressed
		u32 new_buttons = pad.Buttons;
		u32 held_dirs = new_buttons & old_buttons & REPEAT_MASK;
		if( held_dirs != 0 && (new_buttons & REPEAT_MASK) == (old_buttons & REPEAT_MASK) )
		{
			++held_frames;
			if( held_frames >= REPEAT_DELAY_FRAMES )
			{
				held_frames = REPEAT_DELAY_FRAMES - REPEAT_RATE_FRAMES;
				old_buttons &= ~held_dirs;
			}
		}
		else
		{
			held_frames = 0;
		}

		const bool input = old_buttons != new_buttons || stick_x != 0 || stick_y != 0;
		if( input )
		{
			redraw_frames = REDRAW_AFTER_INPUT_FRAMES;
		}

		mpContext->Update( elapsed_time );

		Update( elapsed_time, stick, old_buttons, new_buttons );

		if( redraw_frames > 0 || ++idle_frames >= IDLE_REDRAW_FRAMES || UIScript_Active() )
		{
			if( redraw_frames > 0 ) --redraw_frames;
			idle_frames = 0;

			mpContext->BeginRender();
			Render();
			mpContext->EndRender();		// waits for vblank
			UIScript_AfterPresent();
		}
		else
		{
			// Nothing changed: leave the last frame on screen and just wait.
		#ifdef DAEDALUS_PSP
			sceDisplayWaitVblankStart();
		#endif
		}
	}

	//
	//	Wait until all buttons are release before continuing
	//  We do this to avoid any undesirable button input after returning to the emulation from pause menu.
	//
	while( (pad.Buttons) != 0 ) // XX Really needed?
	{
		sceCtrlPeekBufferPositive(&pad, 1);
		pad.Buttons = UIScript_Buttons( pad.Buttons );
	}
}
