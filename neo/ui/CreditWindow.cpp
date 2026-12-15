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
 * (hhCreditWindow : hhSplineWindow). Layout, defaults and logic follow that code; the source is
 * written from scratch. Member names are mine.
 */

#include "precompiled.h"
#pragma hdrstop

#include "DeviceContext.h"
#include "Window.h"
#include "UserInterfaceLocal.h"
#include "CreditWindow.h"

void hhCreditWindow::CommonInit()
{
	creditActive = false;
}

hhCreditWindow::hhCreditWindow( idUserInterfaceLocal* g ) : hhSplineWindow( g )
{
	CommonInit();
}

void hhCreditWindow::Redraw( float x, float y, bool hud )
{
	hhSplineWindow::Redraw( x, y, hud );

	if( creditActive && ( bool )visible && actualY < 350.0f )
	{
		ResetTime( 0 );
	}
}

/*
================
hhCreditWindow::RunNamedEvent

Retail runs idWindow::RunNamedEvent (not a spline version) before handling the three events.
================
*/
void hhCreditWindow::RunNamedEvent( const char* eventName )
{
	idWindow::RunNamedEvent( eventName );

	if( idStr::Icmp( eventName, "Reset" ) == 0 )
	{
		ResetSpline();
	}
	else if( idStr::Icmp( eventName, "Enable" ) == 0 )
	{
		creditActive = true;
	}
	else if( idStr::Icmp( eventName, "Disable" ) == 0 )
	{
		creditActive = false;
	}
}

void hhCreditWindow::WriteToSaveGame( idFile* savefile )
{
	hhSplineWindow::WriteToSaveGame( savefile );
	savefile->WriteBool( creditActive );
}

void hhCreditWindow::ReadFromSaveGame( idFile* savefile )
{
	hhSplineWindow::ReadFromSaveGame( savefile );
	savefile->ReadBool( creditActive );
}
