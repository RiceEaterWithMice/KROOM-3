/*
===========================================================================

Doom 3 BFG Edition GPL Source Code
Copyright (C) 1993-2012 id Software LLC, a ZeniMax Media company.

This file is part of the Doom 3 BFG Edition GPL Source Code ("Doom 3 BFG Edition Source Code").

Doom 3 BFG Edition Source Code is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Doom 3 BFG Edition Source Code is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Doom 3 BFG Edition Source Code.  If not, see <http://www.gnu.org/licenses/>.

In addition, the Doom 3 BFG Edition Source Code is also subject to certain additional terms. You should have received a copy of these additional terms immediately following the terms and conditions of the GNU General Public License which accompanied the Doom 3 BFG Edition Source Code.  If not, please request a copy in writing from id Software at the address below.

If you have questions concerning this license or the applicable additional terms, you may contact in writing id Software LLC, c/o ZeniMax Media Inc., Suite 120, Rockville, Maryland 20850 USA.

===========================================================================
*/

/*
 * Prey (2006) retail GUI window, reconstructed from the retail Mac PREY i386 slice
 * (hhKeyWindow, base idWindow). Layout, defaults and logic follow that code; the source is
 * written from scratch. Member names are mine.
 */

#include "precompiled.h"
#pragma hdrstop

#include "DeviceContext.h"
#include "Window.h"
#include "UserInterfaceLocal.h"
#include "KeyWindow.h"

void hhKeyWindow::CommonInit()
{
	pressedMat = NULL;
	highlightMat = NULL;
	key = "";
	bindWindow = NULL;
	titleWindow = NULL;
}

hhKeyWindow::hhKeyWindow( idUserInterfaceLocal* g ) : idWindow( g )
{
	gui = g;
	CommonInit();
}

/*
================
hhKeyWindow::SetDefaults

Retail calls idWindow::SetDefaults first, which only re-applies the idWindow::CommonInit
values. That is a no-op on a fresh window, so only the key specific values are set here.
================
*/
void hhKeyWindow::SetDefaults()
{
	idWindow::SetDefaults();
	matColor = idVec4( 0.8f, 0.8f, 0.8f, 1.0f );
	foreColor = colorWhite;
	textScale = 0.2f;
	textAlign = idDeviceContext::ALIGN_CENTER;
	textAligny = 2.0f;
	textShadow = 1;

	backGroundName = "guis/assets/help/key.tga";
	SetupBackground();

	pressedMat = declManager->FindMaterial( "guis/assets/help/keyhighlighted.tga", true );
	pressedMat->SetSort( SS_GUI );
	highlightMat = declManager->FindMaterial( "guis/assets/help/keyhighlighted.tga", true );
	highlightMat->SetSort( SS_GUI );

	borderColor = colorWhite;
	borderSize = 0.0f;
	ClearFlag( WIN_BORDER );
}

bool hhKeyWindow::ParseInternalVar( const char* _name, idParser* src )
{
	if( idStr::Icmp( _name, "pressedImage" ) == 0 )
	{
		idStr name;
		ParseString( src, name );
		pressedMat = declManager->FindMaterial( name.c_str(), true );
		pressedMat->SetSort( SS_GUI );
		return true;
	}
	if( idStr::Icmp( _name, "highlightImage" ) == 0 )
	{
		idStr name;
		ParseString( src, name );
		highlightMat = declManager->FindMaterial( name.c_str(), true );
		highlightMat->SetSort( SS_GUI );
		return true;
	}
	return idWindow::ParseInternalVar( _name, src );
}

bool hhKeyWindow::ParseInternalVar( const char* _name, idTokenParser* src )
{
	if( idStr::Icmp( _name, "pressedImage" ) == 0 )
	{
		idStr name;
		ParseString( src, name );
		pressedMat = declManager->FindMaterial( name.c_str(), true );
		pressedMat->SetSort( SS_GUI );
		return true;
	}
	if( idStr::Icmp( _name, "highlightImage" ) == 0 )
	{
		idStr name;
		ParseString( src, name );
		highlightMat = declManager->FindMaterial( name.c_str(), true );
		highlightMat->SetSort( SS_GUI );
		return true;
	}
	return idWindow::ParseInternalVar( _name, src );
}

idWinVar* hhKeyWindow::GetWinVarByName( const char* _name, bool fixup, drawWin_t** owner )
{
	if( idStr::Icmp( _name, "key" ) == 0 )
	{
		return &key;
	}
	return idWindow::GetWinVarByName( _name, fixup, owner );
}

void hhKeyWindow::PostParse()
{
	idWindow::PostParse();
	key.SetGuiInfo( gui->GetStateDict(), key );
	key.Update();
}

/*
================
hhKeyWindow::SetBinding

Retail does not use the argument: the body only clears the bind and title window pointers.
================
*/
void hhKeyWindow::SetBinding( const char* )
{
	bindWindow = NULL;
	titleWindow = NULL;
}

void hhKeyWindow::SetMatColor( const idVec4& color )
{
	matColor = color;
}

bool hhKeyWindow::IsKeyDown()
{
	return idKeyInput::IsDown( idKeyInput::StringToKeyNum( key.c_str() ) );
}

/*
================
hhKeyWindow::DrawBackground

The key cap shows the pressed image while the key is held, and the highlight image while the
cursor is over the (visible) bind or title window.
================
*/
void hhKeyWindow::DrawBackground( const idRectangle& drawRect )
{
	const idMaterial* saved = background;

	if( IsKeyDown() && pressedMat )
	{
		background = pressedMat;
	}

	if( highlightMat )
	{
		if( bindWindow && bindWindow->IsReallyVisible() && bindWindow->Contains( gui->CursorX(), gui->CursorY() ) )
		{
			background = highlightMat;
		}
		if( titleWindow && titleWindow->IsReallyVisible() && titleWindow->Contains( gui->CursorX(), gui->CursorY() ) )
		{
			background = highlightMat;
		}
	}

	idWindow::DrawBackground( drawRect );
	background = saved;
}

// the border is shown while the key is down
void hhKeyWindow::DrawBorderAndCaption( const idRectangle& drawRect )
{
	if( IsKeyDown() )
	{
		SetFlag( WIN_BORDER );
	}
	else
	{
		ClearFlag( WIN_BORDER );
	}
	idWindow::DrawBorderAndCaption( drawRect );
}
