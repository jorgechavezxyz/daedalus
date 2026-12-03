// Test-only aid (built only with -DDAEDALUS_UI_SCRIPT): replays PSP button presses
// from "ui_script.txt" and dumps menu screenshots, so the UI can be checked
// headlessly in an emulator. Lines (vblank counts from the first poll):
//   <from> <to> [UP] [DOWN] [LEFT] [RIGHT] [CROSS] [CIRCLE] [SQUARE] [TRIANGLE] [L] [R] [START] [SELECT]
//   <at> SHOT <name>          -> writes ui_<name>.ppm of the displayed frame
#ifndef UI_UISCRIPT_H_
#define UI_UISCRIPT_H_

#include "Base/Types.h"

#ifdef DAEDALUS_UI_SCRIPT
u32		UIScript_Buttons( u32 buttons );		// returns buttons with scripted presses OR'd in
void	UIScript_AfterPresent();				// takes any due screenshot
bool	UIScript_Active();
#else
inline u32	UIScript_Buttons( u32 buttons )		{ return buttons; }
inline void	UIScript_AfterPresent()				{}
inline bool	UIScript_Active()					{ return false; }
#endif

#endif // UI_UISCRIPT_H_
