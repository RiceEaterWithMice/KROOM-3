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
#include "CreditWindow.h"

void hhCreditWindow::CommonInit()
{
	resetCount = 0;
}

hhCreditWindow::hhCreditWindow( idUserInterfaceLocal* g ) : hhSplineWindow( g )
{
	CommonInit();
}

void hhCreditWindow::ResetSpline()
{
	resetCount++;
	hhSplineWindow::ResetSpline();
}

void hhCreditWindow::RunNamedEvent( const char* eventName )
{
	if( idStr::Icmp( eventName, "creditsStart" ) == 0 )
	{
		StartSplineIn();
	}
	else if( idStr::Icmp( eventName, "creditsStop" ) == 0 )
	{
		StopSpline();
	}
	hhSplineWindow::RunNamedEvent( eventName );
}

void hhCreditWindow::WriteToSaveGame( idFile* savefile )
{
	hhSplineWindow::WriteToSaveGame( savefile );
	savefile->WriteInt( resetCount );
}

void hhCreditWindow::ReadFromSaveGame( idFile* savefile )
{
	hhSplineWindow::ReadFromSaveGame( savefile );
	savefile->ReadInt( resetCount );
}
