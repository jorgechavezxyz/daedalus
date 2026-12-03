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

#include <string>
#include <vector>
#include <map>
#include <algorithm>

#include <iostream>
#include <cctype>
#include <fstream>
#include <string_view>

#include "Base/Types.h"
#include "UI/Menu.h"
#include "Core/ROM.h"
#include "RomFile/RomSettings.h"
#include "Graphics/ColourValue.h"
#include "Graphics/NativeTexture.h"
#include "Input/InputManager.h"
#include "Utility/MathUtil.h"

#include "DrawTextUtilities.h"
#include "Menu.h"
#include "RomSelectorComponent.h"
#include "UIContext.h"
#include "UIScreen.h"



#include "Interface/Preferences.h"
#include "Dialogs.h"
#include "UITheme.h"
#include "RomFile/RomFile.h"

namespace
{

#ifdef DAEDALUS_ENABLE_ASSERTS
	DAEDALUS_STATIC_ASSERT( std::size( gCategoryLetters ) == NUM_CATEGORIES +1 );
#endif
	ECategory		GetCategory( char c )
	{
		if (c < 0)
			return C_UNK;

		if( std::isalpha( c ))
		{
			c = std::tolower( c );
			return ECategory( C_A + (c - 'a') );
		}
		else if(std::isdigit(c) )
		{
			return C_NUMBERS;
		}
		else
		{
			return C_UNK;
		}
	}

	char	GetCategoryLetter( ECategory category )
	{
#ifdef DAEDALUS_ENABLE_ASSERTS
		DAEDALUS_ASSERT( category >= 0 && category < NUM_CATEGORIES, "Invalid category" );
		#endif
		return gCategoryLetters[ category ];
	}

}

struct SRomInfo
{
	std::filesystem::path mFilename;
	RomID                 mRomID{};
	u32                   mRomSize{};
	ECicType              mCicType{};
	RomSettings           mSettings;

	SRomInfo(const std::filesystem::path& filename)
		: mFilename(filename)
	{
		if (ROM_GetRomDetailsByFilename(filename, &mRomID, &mRomSize, &mCicType))
		{
			// Try to load from DB first
			if (!CRomSettingsDB::Get()->GetSettings(mRomID, &mSettings))
			{
				mSettings.Comment = "Unknown";

				// Attempt to read internal game name
				if (!ROM_GetRomName(filename, mSettings.GameName))
				{
					mSettings.GameName = filename.filename().string();
				}
				mSettings.GameName = mSettings.GameName.substr(0, 63);

				// Store basic fallback
				CRomSettingsDB::Get()->SetSettings(mRomID, mSettings);
			}
		}
		else
		{
			// Failed to get ROM details
			mSettings.GameName = "Can't get rom info";
			return;
		}

		ESaveType homebrew_save_type;
		if (ROM_GetHomebrewSaveType(filename, &homebrew_save_type))
		{
			{
				mSettings.SaveType = homebrew_save_type;

				if (!ROM_GetRomName(filename, mSettings.GameName))
				{
					mSettings.GameName = filename.filename().string();
				}
				mSettings.GameName = mSettings.GameName.substr(0, 63);

				// Save updated settings with AHH override
				CRomSettingsDB::Get()->SetSettings(mRomID, mSettings);
			}
		}
	}
};

ECategory Categorise( std::string_view name )
{

	if (name.empty())
		return ECategory::C_UNK;
	return GetCategory(name[0]);
}

bool SortByGameName( const SRomInfo * a, const SRomInfo * b )
{
	// Sort by the category first, then on the actual string.
	auto	cat_a =  Categorise( a->mSettings.GameName.c_str() );
	auto	cat_b = Categorise( b->mSettings.GameName.c_str() );

	if( cat_a != cat_b )
	{
		return cat_a < cat_b;
	}

	return ( a->mSettings.GameName < b->mSettings.GameName );
}

//Lifting this out makes it remmember last choosen ROM
//Could probably be fixed better but C++ is giving me an attitude //Corn
u32 mCurrentSelection = 0;

class IRomSelectorComponent : public CRomSelectorComponent
{
	public:

		IRomSelectorComponent( CUIContext * p_context, std::function<void(const char*)> on_rom_selected );
		~IRomSelectorComponent();

		// CUIComponent
		virtual void				Update( float elapsed_time, const glm::vec2 & stick, u32 old_buttons, u32 new_buttons );
		virtual void				Render();

	private:
				void				UpdateROMList();
				void				RenderPreview();
				void				RenderRomList();
				void				RenderCategoryList();

				void				AddRomDirectory(const std::filesystem::path& p_roms_dir, std::vector<SRomInfo*> & roms);

				ECategory			GetCurrentCategory() const;

				void				DrawInfoText( CUIContext * p_context, s32 y, const char * field_txt, const char * value_txt );

	private:
		std::function<void(const char*)> mOnRomSelected;
		std::vector<SRomInfo*>		mRomsList;
		std::map< ECategory, u32> 	mRomCategoryMap;
		u32							mFirstVisible;			// first row shown in the list
		float						mSelectionAccumulator;
		std::string					mSelectedRom;

		bool						mDisplayFilenames;
	//	bool						mDisplayInfo;

		std::shared_ptr<CNativeTexture>		mpPreviewTexture;
		u32							mPreviewIdx;
		float						mPreviewLoadedTime;		// How long the preview has been loaded (so we can fade in)
		float						mTimeSinceScroll;		

		float						mLetterTime;			// time left to show the A-Z jump overlay
};

CRomSelectorComponent::CRomSelectorComponent( CUIContext * p_context )
:	CUIComponent( p_context )
{}

CRomSelectorComponent::~CRomSelectorComponent() {}


CRomSelectorComponent *	CRomSelectorComponent::Create( CUIContext * p_context, std::function<void(const char*)> on_rom_selected )
{
	return new IRomSelectorComponent( p_context, on_rom_selected );
}

IRomSelectorComponent::IRomSelectorComponent( CUIContext * p_context, std::function<void(const char*)> on_rom_selected )
:	CRomSelectorComponent( p_context )
,	mOnRomSelected( std::move(on_rom_selected) )
//,	mCurrentSelection( 0 )
,	mFirstVisible( 0 )
,	mSelectionAccumulator( 0 )
,	mpPreviewTexture( nullptr )
,	mPreviewIdx( static_cast<u32>(-1) )
,	mPreviewLoadedTime( 0.0f )
,	mTimeSinceScroll( 0.0f )
,	mLetterTime( 0.0f )
{

	AddRomDirectory( "Roms", mRomsList );
	std::stable_sort( mRomsList.begin(), mRomsList.end(), SortByGameName );

	// Build up a map of the first location for each initial letter
	for( u32 i = 0; i < mRomsList.size(); ++i )
	{
		std::string_view gameName = mRomsList[ i ]->mSettings.GameName;
		auto		category = Categorise( gameName );

		if( mRomCategoryMap.find( category ) == mRomCategoryMap.end() )
		{
			mRomCategoryMap[ category ] = i;
		}
	}
}

IRomSelectorComponent::~IRomSelectorComponent()
{
	for(std::vector<SRomInfo*>::iterator it = mRomsList.begin(); it != mRomsList.end(); ++it)
	{
		auto	p_rominfo = *it;

		delete p_rominfo;
	}
	mRomsList.clear();

}
void	IRomSelectorComponent::AddRomDirectory(const std::filesystem::path &p_roms_dir, std::vector<SRomInfo*> & roms)
{
	// A missing folder must not end the program (first run): create it and show an empty list.
	// Copyright (C) 2026 jorgechavezxyz (PSP64)
	std::error_code ec;
	std::filesystem::create_directories( p_roms_dir, ec );
	for (const auto& entry : std::filesystem::directory_iterator(p_roms_dir, ec))
	{
		if (entry.is_regular_file())
		{
			const std::filesystem::path& rom_filename = entry.path().filename();
			
			// Skip macOS metadata 
			if (rom_filename.string().starts_with("._"))
				continue;
			
				if(std::find(valid_extensions.begin(), valid_extensions.end(), rom_filename.extension()) != valid_extensions.end())
			{
				auto p_rom_info = new SRomInfo(entry);
				roms.emplace_back( p_rom_info);
			}
		}
	}
}
//Refresh ROM list

void	IRomSelectorComponent::UpdateROMList()
{
	for( auto * p_rominfo : mRomsList )
	{
		delete p_rominfo;
	}
	mRomsList.clear();
	mRomCategoryMap.clear();

	mFirstVisible = 0;
	mSelectionAccumulator = 0;
	mpPreviewTexture = NULL;
	mPreviewIdx= u32(-1);

	AddRomDirectory( "Roms", mRomsList );
	stable_sort( mRomsList.begin(), mRomsList.end(), SortByGameName );

	// Build up a map of the first location for each initial letter
	for( u32 i = 0; i < mRomsList.size(); ++i )
	{
		const char *	p_gamename = mRomsList[ i ]->mSettings.GameName.c_str();
		auto	category =  Categorise( p_gamename );

		if( mRomCategoryMap.find( category ) == mRomCategoryMap.end() )
		{
			mRomCategoryMap[ category ] = i;
		}
	}
}

ECategory	IRomSelectorComponent::GetCurrentCategory() const
{
	if( !mRomsList.empty() )
	{
		return Categorise( mRomsList[ mCurrentSelection ]->mSettings.GameName.c_str() );
	}

	return C_NUMBERS;
}

namespace
{
	constexpr s32 kListTop		= UITheme::kContentTop;
	constexpr s32 kListBottom	= UITheme::kFooterTop - 4 * multipler;
	constexpr u32 kVisibleRows	= u32( (kListBottom - kListTop) / UITheme::kRowH );
	constexpr float kLetterShowTime = 0.7f;
}

void IRomSelectorComponent::DrawInfoText(  CUIContext * p_context, s32 y, const char * field_txt, const char * value_txt  )
{
	p_context->DrawTextScale( UITheme::kPanelX, y, UITheme::kSmallScale, field_txt, UITheme::TextDim() );
	const s32 w = s32( p_context->GetTextWidth( value_txt ) * UITheme::kSmallScale );
	p_context->DrawTextScale( UITheme::kPanelX + UITheme::kPanelW - w, y, UITheme::kSmallScale, value_txt, UITheme::Value() );
}

void IRomSelectorComponent::RenderPreview()
{
	u8 alpha = 255;
	if( mPreviewLoadedTime < PREVIEW_FADE_TIME )
	{
		alpha = u8( mPreviewLoadedTime * 255.f / PREVIEW_FADE_TIME );
	}
	UITheme::DrawPreviewBox( mpContext, mpPreviewTexture, alpha, mCurrentSelection < mRomsList.size() ? "No preview" : "" );

	if( mCurrentSelection >= mRomsList.size() )
		return;

	const auto * p_rominfo = mRomsList[ mCurrentSelection ];
	const s32 line_h = s32( mpContext->GetFontHeight() * UITheme::kSmallScale ) + 2 * multipler;
	s32 y = UITheme::kContentTop + UITheme::kPanelImageH + line_h + 4 * multipler;

	char rom_size[ 16 ];
	snprintf( rom_size, sizeof( rom_size ), "%u MB", unsigned( p_rominfo->mRomSize / (1024 * 1024) ) );
	DrawInfoText( mpContext, y, "Boot", ROM_GetCicName( p_rominfo->mCicType ) );						y += line_h;
	DrawInfoText( mpContext, y, "Country", ROM_GetCountryNameFromID( p_rominfo->mRomID.CountryID ) );	y += line_h;
	DrawInfoText( mpContext, y, "Size", rom_size );														y += line_h;
	DrawInfoText( mpContext, y, "Save", ROM_GetSaveTypeName( p_rominfo->mSettings.SaveType ) );			y += line_h;
	DrawInfoText( mpContext, y, "Expansion Pak", ROM_GetExpansionPakUsageName( p_rominfo->mSettings.ExpansionPakUsage ) );
}

void IRomSelectorComponent::RenderRomList()
{
	const u32 total = mRomsList.size();
	const u32 last = std::min<u32>( total, mFirstVisible + kVisibleRows );
	const s32 text_right = UITheme::kListRight;

	// Clip long names to the list column
#ifdef DAEDALUS_PSP
	sceGuEnable(GU_SCISSOR_TEST);
	sceGuScissor( 0, kListTop, text_right + 6 * multipler, kListBottom );
#endif

	s32 y = kListTop;
	for( u32 i = mFirstVisible; i < last; ++i, y += UITheme::kRowH )
	{
		const bool selected = i == mCurrentSelection;
		if( selected )
		{
			UITheme::DrawSelectionBand( mpContext, 0, y, text_right + 6 * multipler, UITheme::kRowH );
		}

		const SRomInfo * p_rominfo = mRomsList[ i ];
		const std::string & name = mDisplayFilenames ? p_rominfo->mFilename.filename().string() : p_rominfo->mSettings.GameName;
		mpContext->DrawText( UITheme::kMarginX, y + UITheme::kRowH - 5 * multipler, name, selected ? UITheme::TextSelected() : UITheme::Text() );
	}

#ifdef DAEDALUS_PSP
	sceGuScissor( 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT );
#endif

	UITheme::DrawScrollbar( mpContext, text_right + 9 * multipler, kListTop, kVisibleRows * UITheme::kRowH, mFirstVisible, kVisibleRows, total );
}

void IRomSelectorComponent::RenderCategoryList()
{
	// Big letter overlay shown briefly after an A-Z jump (Left/Right)
	if( mLetterTime <= 0.0f || mRomsList.empty() )
		return;

	const s32 size = 44 * multipler;
	const s32 x = (UITheme::kListRight - size) / 2;
	const s32 y = kListTop + (kListBottom - kListTop - size) / 2;
	mpContext->DrawRect( x, y, size, size, c32( 0x1c, 0x1e, 0x23, 0xe0 ) );
	mpContext->DrawRect( x, y + size - 2 * multipler, size, 2 * multipler, UITheme::Accent() );

	char letter[ 2 ] = { char( std::toupper( GetCategoryLetter( GetCurrentCategory() ) ) ), '\0' };
	mpContext->SetFontStyle( CUIContext::FS_HEADING );
	mpContext->DrawTextAlign( x, x + size, AT_CENTRE, y + size / 2 + 8 * multipler, letter, UITheme::TextSelected() );
	mpContext->SetFontStyle( CUIContext::FS_REGULAR );
}

void IRomSelectorComponent::Render()
{
	mpContext->SetFontStyle( CUIContext::FS_REGULAR );

	if( mRomsList.empty() )
	{
		s32 y = kListTop;
		for( const auto & line : gNoRomsText )
		{
			y += mpContext->DrawTextArea( UITheme::kMarginX, y, SCREEN_WIDTH - 2 * UITheme::kMarginX, kListBottom - y, line, UITheme::Text(), VA_TOP );
			y += 4 * multipler;
		}
		return;
	}

	RenderRomList();
	RenderPreview();
	RenderCategoryList();
}

void	IRomSelectorComponent::Update( float elapsed_time, const glm::vec2 & stick, u32 old_buttons, u32 new_buttons )
{
	static const float	SCROLL_RATE_PER_SECOND = 25.0f;		// 25 roms/second

	/*Apply stick deadzone preference in the RomSelector menu*/
	glm::vec2 stick_dead = ApplyDeadzone( stick, gGlobalPreferences.StickMinDeadzone, gGlobalPreferences.StickMaxDeadzone );

	mSelectionAccumulator += stick_dead.y * SCROLL_RATE_PER_SECOND * elapsed_time;

	// Keep the accumulator out of NaN (e.g. with 100/100 deadzones)
	if( !(mSelectionAccumulator<0) && !(mSelectionAccumulator>0))
	  mSelectionAccumulator=0.0f;

	if( mLetterTime > 0.0f )
		mLetterTime -= elapsed_time;

	auto current_category =  GetCurrentCategory();
	u32	initial_selection = mCurrentSelection;

	mDisplayFilenames = (new_buttons & PSP_CTRL_TRIANGLE) != 0;

	if(old_buttons != new_buttons && !mRomsList.empty())
	{
		const u32 pressed = new_buttons & ~old_buttons;

		if(pressed & PSP_CTRL_LEFT)
		{
			// Jump to the previous letter that has roms
			while(current_category > 0)
			{
				current_category = ECategory( current_category - 1 );
				auto it = mRomCategoryMap.find( current_category );
				if( it != mRomCategoryMap.end() )
				{
					mCurrentSelection = it->second;
					break;
				}
			}
			mLetterTime = kLetterShowTime;
		}
		if(pressed & PSP_CTRL_RIGHT)
		{
			// Jump to the next letter that has roms
			while(current_category < NUM_CATEGORIES-1)
			{
				current_category = ECategory( current_category + 1 );
				auto it =  mRomCategoryMap.find( current_category );
				if( it != mRomCategoryMap.end() )
				{
					mCurrentSelection = it->second;
					break;
				}
			}
			mLetterTime = kLetterShowTime;
		}
		if(pressed & PSP_CTRL_UP)
		{
			if(mCurrentSelection > 0)
			{
				mCurrentSelection--;
			}
		}
		if(pressed & PSP_CTRL_DOWN)
		{
			if(mCurrentSelection < mRomsList.size() - 1)
			{
				mCurrentSelection++;
			}
		}

		if((pressed & PSP_CTRL_START) || (pressed & PSP_CTRL_CROSS))
		{
			if(mCurrentSelection < mRomsList.size())
			{
				mSelectedRom = mRomsList[ mCurrentSelection ]->mFilename.string();
				if(mOnRomSelected != NULL)
				{
					mOnRomSelected( mSelectedRom.data() );
				}
			}
		}
		else if(pressed & PSP_CTRL_SELECT)
		{
			// Delete the rom file, after confirmation
			if(mCurrentSelection < mRomsList.size())
			{
				mSelectedRom = mRomsList[ mCurrentSelection ]->mFilename.string();
				const std::string prompt = "Delete " + mRomsList[ mCurrentSelection ]->mFilename.filename().string() + "?";
				if( gShowDialog->Render( mpContext, prompt.c_str(), false ) )
				{
					remove( mSelectedRom.c_str() );
					UpdateROMList();
					if( !mRomsList.empty() && mCurrentSelection >= mRomsList.size() )
						mCurrentSelection = mRomsList.size() - 1;
				}
			}
		}
	}

	//	Apply the selection accumulator
	while(mSelectionAccumulator >= 1.0f)
	{
		if(mCurrentSelection + 1 < mRomsList.size())
		{
			mCurrentSelection++;
		}
		mSelectionAccumulator -= 1.0f;
	}
	while(mSelectionAccumulator <= -1.0f)
	{
		if(mCurrentSelection > 0)
		{
			mCurrentSelection--;
		}
		mSelectionAccumulator += 1.0f;
	}

	if( mCurrentSelection >= mRomsList.size() )
		mCurrentSelection = mRomsList.empty() ? 0 : mRomsList.size() - 1;

	//	Scroll to keep the selection in view (no easing: cheap and crisp)
	mFirstVisible = UITheme::ScrollFirst( mCurrentSelection, mFirstVisible, kVisibleRows, mRomsList.size() );

	//	Increase a timer is the current selection is still the same (i.e. if we've not scrolled)
	if( initial_selection == mCurrentSelection )
	{
		mTimeSinceScroll += elapsed_time;
	}
	else
	{
		mTimeSinceScroll = 0;
	}

	//	If the current selection is different from the preview, invalidate the picture.
	if( mCurrentSelection < mRomsList.size() && mPreviewIdx != mCurrentSelection )
	{
		mPreviewLoadedTime -= elapsed_time;
		if(mPreviewLoadedTime < 0.0f)
			mPreviewLoadedTime = 0.0f;

		//	If we've waited long enough since starting to scroll, try and load the preview image
		//	Note that it may fail, so we sort out the other flags regardless.
		if( mTimeSinceScroll > PREVIEW_SCROLL_WAIT )
		{
			mpPreviewTexture = nullptr;
			mPreviewLoadedTime = 0.0f;
			mPreviewIdx = mCurrentSelection;

			if( !mRomsList[ mCurrentSelection ]->mSettings.Preview.empty() )
			{
				const std::filesystem::path gPreviewDirectory = "Resources/Preview";
				const std::filesystem::path previewPath = mRomsList[mCurrentSelection]->mSettings.Preview;
				const std::filesystem::path preview_filename = gPreviewDirectory / previewPath;
				mpPreviewTexture = CNativeTexture::CreateFromPng( preview_filename.c_str(), TexFmt_8888 );
			}
		}
	}

	//	Once the preview has been loaded, increase a timer to fade us in.
	if( mPreviewIdx == mCurrentSelection )
	{
		mPreviewLoadedTime += elapsed_time;
		if(mPreviewLoadedTime > PREVIEW_FADE_TIME)
			mPreviewLoadedTime = PREVIEW_FADE_TIME;
	}
}
