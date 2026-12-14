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
#include "SplineWindow.h"

void hhSplineWindow::CommonInit()
{
	idWindow::CommonInit();

	numPoints = 16;
	numTrails = 1;
	trailOffset = 0.1f;
	enabled = true;
	running = false;
	startTime = 0;
	lastTime = 0;
	onStart = onCallReset = onCallEnable = onCallDisable = NULL;
}

hhSplineWindow::hhSplineWindow( idUserInterfaceLocal* g ) : idWindow( g )
{
	gui = g;
	CommonInit();
}

hhSplineWindow::~hhSplineWindow()
{
	delete onStart;
	delete onCallReset;
	delete onCallEnable;
	delete onCallDisable;
}

bool hhSplineWindow::ParseInternalVar( const char* _name, idParser* src )
{
	if( idStr::Icmp( _name, "splinePoints" ) == 0 )
	{
		numPoints = idMath::ClampInt( 2, 256, src->ParseInt() );
		return true;
	}
	if( idStr::Icmp( _name, "trails" ) == 0 )
	{
		numTrails = idMath::ClampInt( 1, 32, src->ParseInt() );
		return true;
	}
	if( idStr::Icmp( _name, "trailOffset" ) == 0 )
	{
		trailOffset = src->ParseFloat();
		return true;
	}

	idGuiScriptList** list = NULL;
	if( idStr::Icmp( _name, "onStart" ) == 0 )
	{
		list = &onStart;
	}
	else if( idStr::Icmp( _name, "onCallReset" ) == 0 )
	{
		list = &onCallReset;
	}
	else if( idStr::Icmp( _name, "onCallEnable" ) == 0 )
	{
		list = &onCallEnable;
	}
	else if( idStr::Icmp( _name, "onCallDisable" ) == 0 )
	{
		list = &onCallDisable;
	}
	if( list )
	{
		delete *list;
		*list = new( TAG_OLD_UI ) idGuiScriptList;
		return ParseScript( src, **list );
	}

	return idWindow::ParseInternalVar( _name, src );
}

void hhSplineWindow::RunCall( idGuiScriptList* list )
{
	if( list )
	{
		RunScriptList( list );
	}
}

void hhSplineWindow::StartSplineIn()
{
	running = true;
	startTime = lastTime;
	RunCall( onStart );
}

void hhSplineWindow::StopSpline()
{
	running = false;
}

void hhSplineWindow::ResetSpline()
{
	running = false;
	startTime = lastTime;
	RunCall( onCallReset );
}

void hhSplineWindow::UpdateCalls()
{
	// calls are fired from RunNamedEvent; nothing is polled per frame
}

void hhSplineWindow::RunNamedEvent( const char* eventName )
{
	if( idStr::Icmp( eventName, "splineIn" ) == 0 )
	{
		StartSplineIn();
	}
	else if( idStr::Icmp( eventName, "Reset" ) == 0 )
	{
		ResetSpline();
	}
	else if( idStr::Icmp( eventName, "Enable" ) == 0 )
	{
		enabled = true;
		RunCall( onCallEnable );
	}
	else if( idStr::Icmp( eventName, "Disable" ) == 0 )
	{
		enabled = false;
		StopSpline();
		RunCall( onCallDisable );
	}
	idWindow::RunNamedEvent( eventName );
}

void hhSplineWindow::DrawBackground( const idRectangle& )
{
	// the background material is the trail sprite, drawn in Draw
}

void hhSplineWindow::Draw( int time, float x, float y )
{
	lastTime = time;

	if( enabled && running && background )
	{
		idRectangle r = rect;
		r.Offset( x, y );

		const float t = idMath::ClampFloat( 0.0f, 1.0f, ( time - startTime ) / ( float )SPLINE_DURATION );
		const float size = idMath::Fmax( 1.0f, r.w / ( float )numPoints );

		for( int i = 0; i < numTrails; i++ )
		{
			const float ti = t - i * trailOffset;
			if( ti < 0.0f )
			{
				continue;
			}
			// GUESS: quadratic curve from bottom-left through top-centre to bottom-right
			const float u = 1.0f - ti;
			const float px = u * u * r.x + 2.0f * u * ti * ( r.x + r.w * 0.5f ) + ti * ti * ( r.x + r.w );
			const float py = u * u * ( r.y + r.h ) + 2.0f * u * ti * r.y + ti * ti * ( r.y + r.h );
			idVec4 color = matColor;
			color.w *= 1.0f - ( float )i / ( float )numTrails;
			dc->DrawMaterial( px - size * 0.5f, py - size * 0.5f, size, size, background, color, matScalex, matScaley );
		}
	}

	idWindow::Draw( time, x, y );
}

void hhSplineWindow::WriteToSaveGame( idFile* savefile )
{
	idWindow::WriteToSaveGame( savefile );
	savefile->WriteBool( enabled );
	savefile->WriteBool( running );
	savefile->WriteInt( startTime );
}

void hhSplineWindow::ReadFromSaveGame( idFile* savefile )
{
	idWindow::ReadFromSaveGame( savefile );
	savefile->ReadBool( enabled );
	savefile->ReadBool( running );
	savefile->ReadInt( startTime );
}
