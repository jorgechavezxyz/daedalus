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
#include "UI/DrawText.h"

#include <stdarg.h>
#include <pspgu.h>
#include <pspdebug.h>

#include "Graphics/NativeTexture.h"
#include "intraFont.h"

#include "Base/Macros.h"
#include "Interface/Preferences.h"
#include "Utility/Translate.h"

intraFont *gFonts[] =
	{
		nullptr,
		nullptr,
};
DAEDALUS_STATIC_ASSERT(std::size(gFonts) == CDrawText::NUM_FONTS);


void CDrawText::Initialise()
{
	intraFontInit();

	gFonts[F_REGULAR] = intraFontLoad("flash0:/font/ltn8.pgf", INTRAFONT_CACHE_ALL | INTRAFONT_STRING_UTF8);	// Regular/sans-serif
	gFonts[F_LARGE_BOLD] = intraFontLoad("flash0:/font/ltn4.pgf", INTRAFONT_CACHE_ALL | INTRAFONT_STRING_UTF8); // Large/sans-serif/bold

#ifdef DAEDALUS_UI_SCRIPT
	// Test builds: some emulators refuse flash0 opens from homebrew; fall back to a local copy.
	if (gFonts[F_REGULAR] == nullptr)
		gFonts[F_REGULAR] = intraFontLoad("Resources/ltn8.pgf", INTRAFONT_CACHE_ALL | INTRAFONT_STRING_UTF8);
	if (gFonts[F_LARGE_BOLD] == nullptr)
		gFonts[F_LARGE_BOLD] = intraFontLoad("Resources/ltn4.pgf", INTRAFONT_CACHE_ALL | INTRAFONT_STRING_UTF8);
#endif

#ifdef DAEDALUS_ENABLE_ASSERTS
	for (u32 i = 0; i < NUM_FONTS; ++i)
	{
		DAEDALUS_ASSERT(gFonts[i] != NULL, "Unable to load font (or forgot!)");
	}
#endif
}


void CDrawText::Destroy()
{
	for (u32 i = 0; i < NUM_FONTS; ++i)
	{
		intraFontUnload(gFonts[i]);
	}
	intraFontShutdown();
}


u32 CDrawText::Render(EFont font, s32 x, s32 y, float scale, const std::string p_str, u32 length, c32 colour)
{
	return Render(font, x, y, scale, p_str.c_str(), length, colour, c32(0, 0, 0, 160));
}


u32 CDrawText::Render(EFont font_type, s32 x, s32 y, float scale, const std::string p_str, u32 length, c32 colour, c32 drop_colour)
{
#ifdef DAEDALUS_ENABLE_ASSERTS
	DAEDALUS_ASSERT(font_type >= 0 && font_type < (s32)NUM_FONTS, "Invalid font");
#endif
	intraFont *font(gFonts[font_type]);
	if (font)
	{
		sceGuEnable(GU_BLEND);
		sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
		intraFontSetStyle(font, scale, colour.GetColour(), drop_colour.GetColour(), 0, INTRAFONT_ALIGN_LEFT);
		return static_cast<s32>(intraFontPrintEx(font, x, y, Translate_Strings(p_str, length), length)) - x;
	}

	return p_str.length() * 16; // Guess. Better off just returning 0?
}


s32 CDrawText::GetTextWidth(EFont font_type, const std::string p_str, u32 length)
{
#ifdef DAEDALUS_ENABLE_ASSERTS
	DAEDALUS_ASSERT(font_type >= 0 && font_type < (s32)NUM_FONTS, "Invalid font");
#endif
	intraFont *font(gFonts[font_type]);
	if (font)
	{
		intraFontSetStyle(font, 1.0f, 0xffffffff, 0xffffffff, 0, INTRAFONT_ALIGN_LEFT);
		return static_cast<s32>(intraFontMeasureTextEx(font, Translate_Strings(p_str, length), length));
	}

	return p_str.length() * 16; // Return a reasonable value. Better off just returning 0?
}


s32 CDrawText::RenderColumn(EFont font_type, s32 x, s32 y, u32 width, float scale, const std::string & str, c32 colour)
{
	intraFont *font(gFonts[font_type]);
	if (font == nullptr || str.empty())
		return 0;

	sceGuEnable(GU_BLEND);
	sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
	intraFontSetStyle(font, scale, colour.GetColour(), 0, 0, INTRAFONT_ALIGN_LEFT);
	u32 length = str.length();
	const char * text = Translate_Strings(str, length);
	intraFontPrintColumnEx(font, x, y, width, text, length);
	// intraFontPrintColumn returns an x position, so estimate the line count from the width
	const s32 total = static_cast<s32>(intraFontMeasureTextEx(font, text, length));
	return total <= s32(width) ? 1 : (total + s32(width) - 1) / s32(width);
}


s32 CDrawText::GetFontHeight(EFont font_type)
{
#ifdef DAEDALUS_ENABLE_ASSERTS
	DAEDALUS_ASSERT(font_type >= 0 && font_type < (s32)NUM_FONTS, "Invalid font");
#endif
	intraFont *font = gFonts[font_type];
	if (font)
	{
		s32 pixels((s32(font->advancey) + 3) / 4);
		return pixels;
	}

	return 0; // Return a reasonable value. Better off just returning 0?
}
