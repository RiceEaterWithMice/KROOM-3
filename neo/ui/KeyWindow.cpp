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
 * Prey (2006) retail GUI window reconstruction.
 * Names, base classes and variable names come from the symbol table and strings of the retail
 * Mac PREY binary (no disassembly). Behaviour is inferred, not copied: no retail .gui files were
 * available to verify it. Parts marked GUESS need checking against a retail .gui.
 */

#include "precompiled.h"
#pragma hdrstop

#include "DeviceContext.h"
#include "Window.h"
#include "UserInterfaceLocal.h"
#include "KeyWindow.h"

void hhKeyWindow::CommonInit()
{
	idWindow::CommonInit();

	keyName.Clear();
	binding.Clear();
	pressedName = "";
	highlightName = "guis/assets/help/keyhighlighted.tga";
	pressedMat = NULL;
	highlightMat = NULL;
	bindWindow = NULL;
	titleWindow = NULL;
	pressed = false;
}

hhKeyWindow::hhKeyWindow( idUserInterfaceLocal* g ) : idWindow( g )
{
	gui = g;
	CommonInit();
}

bool hhKeyWindow::ParseInternalVar( const char* _name, idParser* src )
{
	if( idStr::Icmp( _name, "keyCode" ) == 0 )
	{
		ParseString( src, keyName );
		return true;
	}
	return idWindow::ParseInternalVar( _name, src );
}

idWinVar* hhKeyWindow::GetWinVarByName( const char* _name, bool fixup, drawWin_t** owner )
{
	if( idStr::Icmp( _name, "pressedImage" ) == 0 )
	{
		return &pressedName;
	}
	if( idStr::Icmp( _name, "highlightImage" ) == 0 )
	{
		return &highlightName;
	}
	return idWindow::GetWinVarByName( _name, fixup, owner );
}

void hhKeyWindow::PostParse()
{
	idWindow::PostParse();

	pressedName.SetMaterialPtr( &pressedMat );
	highlightName.SetMaterialPtr( &highlightMat );
	pressedName.Update();
	highlightName.Update();
	flags |= WIN_CANFOCUS;
}

void hhKeyWindow::SetBinding( const char* b )
{
	binding = b;
	if( keyName.Length() )
	{
		gui->SetStateString( va( "Binding_%s", keyName.c_str() ), binding.c_str() );
	}
}

void hhKeyWindow::SetMatColor( const idVec4& color )
{
	matColor = color;
}

const char* hhKeyWindow::HandleEvent( const sysEvent_t* event, bool* updateVisuals )
{
	if( event->evType == SE_KEY && event->evValue == K_MOUSE1 )
	{
		pressed = ( event->evValue2 != 0 ) && Contains( gui->CursorX(), gui->CursorY() );
	}
	return idWindow::HandleEvent( event, updateVisuals );
}

void hhKeyWindow::DrawBackground( const idRectangle& drawRect )
{
	// the key cap art is drawn in Draw so the state material can replace it
	if( !pressed && !hover && !binding.Length() )
	{
		idWindow::DrawBackground( drawRect );
	}
}

void hhKeyWindow::Draw( int time, float x, float y )
{
	idRectangle r = rect;
	r.Offset( x, y );

	const idMaterial* mat = NULL;
	if( pressed && pressedMat )
	{
		mat = pressedMat;
	}
	else if( ( hover || binding.Length() ) && highlightMat )
	{
		mat = highlightMat;
	}

	if( mat )
	{
		dc->DrawMaterial( r.x, r.y, r.w, r.h, mat, hover ? hoverMatColor : matColor, matScalex, matScaley );
	}
	else if( hover )
	{
		// no highlight art: tint the background instead
		if( background )
		{
			dc->DrawMaterial( r.x, r.y, r.w, r.h, background, hoverMatColor, matScalex, matScaley );
		}
	}

	idWindow::Draw( time, x, y );
}
