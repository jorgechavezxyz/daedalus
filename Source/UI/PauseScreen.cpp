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


#include <stdio.h>

#include <string>


#include "Core/CPU.h"
#include "Core/ROM.h"
#include "RomFile/RomSettings.h"
#include "Graphics/ColourValue.h"
#include "Graphics/GraphicsContext.h"
#include "Utility/MathUtil.h"
#include "DrawTextUtilities.h"
#include "UIContext.h"
#include "UIScreen.h"
#include "AboutComponent.h"
#include "GlobalSettingsComponent.h"
#include "PauseOptionsComponent.h"
#include "PauseScreen.h"

#include "Utility/Translate.h"
#include "Menu.h"
#include "UITheme.h"


namespace {
	enum EMenuOption
	{
		MO_GLOBAL_SETTINGS = 0,
		MO_PAUSE_OPTIONS,
		MO_ABOUT,
		NUM_MENU_OPTIONS,
	};

	const EMenuOption	MO_FIRST_OPTION [[maybe_unused]]= MO_GLOBAL_SETTINGS;
	const EMenuOption	MO_LAST_OPTION  [[maybe_unused]] = MO_ABOUT;

	const char * const	gMenuOptionNames[ NUM_MENU_OPTIONS ] =
	{
		"Settings",
		"Game",
		"About",
	};

	const UITheme::Hint gSettingsHints[] = {
		{ UITheme::G_DPAD_LR, "Change" }, { UITheme::G_CROSS, "Select" }, { UITheme::G_SELECT, "Resume" }, { UITheme::G_LR, "Tabs" } };
	const UITheme::Hint gGameHints[] = {
		{ UITheme::G_CROSS, "Select" }, { UITheme::G_CIRCLE, "Resume" }, { UITheme::G_LR, "Tabs" } };
	const UITheme::Hint gAboutHints[] = {
		{ UITheme::G_SELECT, "Resume" }, { UITheme::G_LR, "Tabs" } };
}

class IPauseScreen : public CPauseScreen, public CUIScreen
{
	public:

		IPauseScreen( CUIContext * p_context );
		~IPauseScreen();

		// CPauseScreen
		virtual void				Run();

		// CUIScreen
		virtual void				Update( float elapsed_time, const glm::vec2 & stick, u32 old_buttons, u32 new_buttons );
		virtual void				Render();
		virtual bool				IsFinished() const									{ return mIsFinished; }


	private:
		static	EMenuOption			GetNextOption( EMenuOption option )					{ return EMenuOption( (option + 1) % NUM_MENU_OPTIONS ); }
		static	EMenuOption			GetPreviousOption( EMenuOption option )				{ return EMenuOption( (option + NUM_MENU_OPTIONS -1) % NUM_MENU_OPTIONS ); }

				EMenuOption			GetPreviousOption() const							{ return GetPreviousOption( mCurrentOption ); }
				EMenuOption			GetCurrentOption() const							{ return mCurrentOption; }
				EMenuOption			GetNextOption() const								{ return GetNextOption( mCurrentOption ); }

				EMenuOption			GetPreviousValidOption() const;
				EMenuOption			GetNextValidOption() const;

				bool				IsOptionValid( EMenuOption option ) const;

				void				OnResume();
				void				OnReset();

	private:
		bool						mIsFinished;

		EMenuOption					mCurrentOption;

		CUIComponent *				mOptionComponents[ NUM_MENU_OPTIONS ];
};


CPauseScreen::~CPauseScreen() {}

std::unique_ptr<CPauseScreen>	CPauseScreen::Create( CUIContext * p_context )
{
	return std::make_unique<IPauseScreen>( p_context );
}


IPauseScreen::IPauseScreen( CUIContext * p_context )
:	CUIScreen( p_context )
,	mIsFinished( false )
,	mCurrentOption( MO_PAUSE_OPTIONS )
{
	for( auto i = 0; i < NUM_MENU_OPTIONS; ++i )
	{
		mOptionComponents[ i ] = NULL;
	}

	mOptionComponents[ MO_GLOBAL_SETTINGS ]	= CGlobalSettingsComponent::Create( mpContext );
	mOptionComponents[ MO_PAUSE_OPTIONS ]	= CPauseOptionsComponent::Create( mpContext, std::bind(&IPauseScreen::OnResume, this), std::bind(&IPauseScreen::OnReset, this ) );
	mOptionComponents[ MO_ABOUT ]			= CAboutComponent::Create( mpContext );

#ifdef DAEDALUS_ENABLE_ASSERTS
	for( u32 i = 0; i < NUM_MENU_OPTIONS; ++i )
	{
		DAEDALUS_ASSERT( mOptionComponents[ i ] != NULL, "Unhandled screen" );
	}
	#endif
}

IPauseScreen::~IPauseScreen()
{
	for( auto i = 0; i < NUM_MENU_OPTIONS; ++i )
	{
		delete mOptionComponents[ i ];
	}
}


EMenuOption		IPauseScreen::GetPreviousValidOption() const
{
	bool			looped = false;
	EMenuOption	 current_option = mCurrentOption;

	do
	{
		current_option = GetPreviousOption( current_option );
		looped = current_option == mCurrentOption;
	}
	while( !IsOptionValid( current_option ) && !looped );

	return current_option;
}


EMenuOption		IPauseScreen::GetNextValidOption() const
{
	bool			looped = false;
	EMenuOption	current_option = mCurrentOption;

	do
	{
		current_option = GetNextOption( current_option );
		looped = current_option == mCurrentOption;
	}
	while( !IsOptionValid( current_option ) && !looped );

	return current_option;
}


bool	IPauseScreen::IsOptionValid( EMenuOption option [[maybe_unused]] ) const
{
	return true;
}


void	IPauseScreen::Update( float elapsed_time, const glm::vec2 & stick, u32 old_buttons, u32 new_buttons )
{
	static bool button_released = false;

	if(!(new_buttons & PSP_CTRL_SELECT) && button_released)
	{
		button_released = false;
		mIsFinished = true;
	}

	if(old_buttons != new_buttons)
	{
		if(new_buttons & PSP_CTRL_LTRIGGER)
		{
			mCurrentOption = GetPreviousValidOption();
			new_buttons &= ~PSP_CTRL_LTRIGGER;
		}
		if(new_buttons & PSP_CTRL_RTRIGGER)
		{
			mCurrentOption = GetNextValidOption();
			new_buttons &= ~PSP_CTRL_RTRIGGER;
		}
		if(new_buttons & PSP_CTRL_SELECT)
		{
			button_released = true;
			new_buttons &= ~PSP_CTRL_SELECT;
		}
		if( mCurrentOption == MO_PAUSE_OPTIONS && (new_buttons & PSP_CTRL_CIRCLE) && !(old_buttons & PSP_CTRL_CIRCLE) )
		{
			OnResume();
			return;
		}
	}

	mOptionComponents[ mCurrentOption ]->Update( elapsed_time, stick, old_buttons, new_buttons );
}


void	IPauseScreen::Render()
{
	UITheme::DrawBackground( mpContext );

	mpContext->SetFontStyle( CUIContext::FS_REGULAR );
	mOptionComponents[ mCurrentOption ]->Render();

	UITheme::DrawTabHeader( mpContext, gMenuOptionNames, nullptr, NUM_MENU_OPTIONS, mCurrentOption );

	switch( mCurrentOption )
	{
	case MO_GLOBAL_SETTINGS:	UITheme::DrawFooter( mpContext, gSettingsHints, std::size( gSettingsHints ) );	break;
	case MO_PAUSE_OPTIONS:		UITheme::DrawFooter( mpContext, gGameHints, std::size( gGameHints ) );			break;
	case MO_ABOUT:				UITheme::DrawFooter( mpContext, gAboutHints, std::size( gAboutHints ) );		break;
	default:					break;
	}
}

void	IPauseScreen::Run()
{
	mIsFinished = false;
	CUIScreen::Run();

#ifdef DAEDALUS_PSP
	CGraphicsContext::Get()->SwitchToChosenDisplay();
#endif
	CGraphicsContext::Get()->ClearAllSurfaces();
}

void IPauseScreen::OnResume()
{
	mIsFinished = true;
}

void IPauseScreen::OnReset()
{
	CPU_Halt("Resetting");
	mIsFinished = true;
}
