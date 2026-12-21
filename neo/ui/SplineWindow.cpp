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
 * (hhSplineWindow, base idWindow). Layout, defaults and logic follow that code; the source is
 * written from scratch. Member names are mine.
 */

#include "precompiled.h"
#pragma hdrstop

#include "DeviceContext.h"
#include "Window.h"
#include "UserInterfaceLocal.h"
#include "SplineWindow.h"

void hhSplineWindow::CommonInit()
{
	running = false;
	stopped = false;
	onStart = false;
	onCallReset = false;
	onCallEnable = false;
	onCallDisable = false;
	splineIn = 1;
	startTime = 0.0f;
	duration = 1000.0f;
	trailOffset = 0.01f;
	trails = 10;
	splinePoints = 5;
}

hhSplineWindow::hhSplineWindow( idUserInterfaceLocal* g ) : idWindow( g )
{
	gui = g;
	CommonInit();
}

hhSplineWindow::~hhSplineWindow()
{
}

void hhSplineWindow::SetDefaults()
{
	idWindow::SetDefaults();
	SetFlag( WIN_NOCLIP );
}

idWinVar* hhSplineWindow::GetWinVarByName( const char* _name, bool fixup, drawWin_t** owner )
{
	if( idStr::Icmp( _name, "onStart" ) == 0 )
	{
		return &onStart;
	}
	if( idStr::Icmp( _name, "onCallReset" ) == 0 )
	{
		return &onCallReset;
	}
	if( idStr::Icmp( _name, "onCallEnable" ) == 0 )
	{
		return &onCallEnable;
	}
	if( idStr::Icmp( _name, "onCallDisable" ) == 0 )
	{
		return &onCallDisable;
	}
	return idWindow::GetWinVarByName( _name, fixup, owner );
}

bool hhSplineWindow::ParseInternalVar( const char* _name, idParser* src )
{
	if( idStr::Icmp( _name, "onStart" ) == 0 )
	{
		onStart = src->ParseBool();
		return true;
	}
	if( idStr::Icmp( _name, "onCallReset" ) == 0 )
	{
		onCallReset = src->ParseBool();
		return true;
	}
	if( idStr::Icmp( _name, "onCallEnable" ) == 0 )
	{
		onCallEnable = src->ParseBool();
		return true;
	}
	if( idStr::Icmp( _name, "onCallDisable" ) == 0 )
	{
		onCallDisable = src->ParseBool();
		return true;
	}
	if( idStr::Icmp( _name, "splineIn" ) == 0 )
	{
		splineIn = src->ParseBool() ? 1 : 0;
		return true;
	}
	if( idStr::Icmp( _name, "duration" ) == 0 )
	{
		duration = src->ParseFloat();
		return true;
	}
	if( idStr::Icmp( _name, "trailOffset" ) == 0 )
	{
		trailOffset = src->ParseFloat();
		return true;
	}
	if( idStr::Icmp( _name, "splinePoints" ) == 0 )
	{
		splinePoints = idMath::ClampInt( 3, 100, src->ParseInt() );
		return true;
	}
	if( idStr::Icmp( _name, "trails" ) == 0 )
	{
		trails = idMath::ClampInt( 1, 1000, src->ParseInt() );
		return true;
	}
	return idWindow::ParseInternalVar( _name, src );
}

bool hhSplineWindow::ParseInternalVar( const char* _name, idTokenParser* src )
{
	if( idStr::Icmp( _name, "onStart" ) == 0 )
	{
		onStart = src->ParseBool();
		return true;
	}
	if( idStr::Icmp( _name, "onCallReset" ) == 0 )
	{
		onCallReset = src->ParseBool();
		return true;
	}
	if( idStr::Icmp( _name, "onCallEnable" ) == 0 )
	{
		onCallEnable = src->ParseBool();
		return true;
	}
	if( idStr::Icmp( _name, "onCallDisable" ) == 0 )
	{
		onCallDisable = src->ParseBool();
		return true;
	}
	if( idStr::Icmp( _name, "splineIn" ) == 0 )
	{
		splineIn = src->ParseBool() ? 1 : 0;
		return true;
	}
	if( idStr::Icmp( _name, "duration" ) == 0 )
	{
		duration = src->ParseFloat();
		return true;
	}
	if( idStr::Icmp( _name, "trailOffset" ) == 0 )
	{
		trailOffset = src->ParseFloat();
		return true;
	}
	if( idStr::Icmp( _name, "splinePoints" ) == 0 )
	{
		splinePoints = idMath::ClampInt( 3, 100, src->ParseInt() );
		return true;
	}
	if( idStr::Icmp( _name, "trails" ) == 0 )
	{
		trails = idMath::ClampInt( 1, 1000, src->ParseInt() );
		return true;
	}
	return idWindow::ParseInternalVar( _name, src );
}

void hhSplineWindow::ResetSpline()
{
	running = false;
	stopped = false;
	startTime = 0.0f;
}

void hhSplineWindow::StopSpline()
{
	running = false;
	stopped = true;
}

void hhSplineWindow::StartSplineIn()
{
	if( ( int )splineIn != 0 )
	{
		running = true;
		stopped = false;
		startTime = ( float )gui->GetTime();
	}
}

/*
================
hhSplineWindow::UpdateCalls

The signal vars are one-shot: each is cleared when consumed.
================
*/
void hhSplineWindow::UpdateCalls()
{
	if( onCallReset )
	{
		onCallReset = false;
		gui->GetDesktop()->RunNamedEvent( "Reset" );
	}
	if( onCallEnable )
	{
		onCallEnable = false;
		gui->GetDesktop()->RunNamedEvent( "Enable" );
	}
	if( onCallDisable )
	{
		onCallDisable = false;
		gui->GetDesktop()->RunNamedEvent( "Disable" );
	}
	if( onStart )
	{
		onStart = false;
		StartSplineIn();
	}
}

void hhSplineWindow::Redraw( float x, float y, bool hud )
{
	UpdateCalls();
	idWindow::Redraw( x, y, hud );
}

/*
================
hhSplineWindow::Draw

Text only, no shadow and no idWindow::Draw. While running, the text is drawn once per trail
(oldest first) with the device context spline parameter set per trail and an alpha that fades
along the trail. Otherwise it is drawn once with foreColor.
================
*/
void hhSplineWindow::Draw( int time, float x, float y )
{
	text.Update();
	if( text.Length() == 0 )
	{
		return;
	}

	const float elapsed = ( float )gui->GetTime() - startTime;
	idVec4 color = foreColor;
	const bool wrap = !( flags & WIN_NOWRAP );
	const float trailStep = trailOffset;

	if( running )
	{
		const float limit = duration + duration * trailStep * ( float )trails;
		if( elapsed > limit )
		{
			running = false;
			stopped = true;
		}
	}

	if( !running || duration == 0.0f )
	{
		dc->DrawText( text, textScale, textAlign, color, textRect, wrap, -1, false, NULL, 0 );
		return;
	}

	float f = idMath::ClampFloat( 0.0f, 1.0f, elapsed / duration );
	const float base = 1.0f - f;
	const int N = trails;
	float T = trailStep;
	int last = N - 1;

	if( elapsed > duration )
	{
		const float tail = ( elapsed - duration ) / ( duration * T * ( float )N );
		const int n = ( int )( ( float )N - ( elapsed - duration ) / ( duration * T ) );
		last = idMath::ClampInt( 0, 999, n - 1 );
		T *= ( 1.0f - tail );
	}

	const float a0 = 1.0f - base;
	const float step = a0 / ( float )N;

	dc->SetSpline( 0.0f, splinePoints );
	for( int i = last; i >= 0; i-- )
	{
		const float alpha = idMath::ClampFloat( 0.0f, 1.0f, a0 - step * ( float )i );
		dc->SetSpline( base + ( float )i * T, splinePoints );
		dc->DrawText( text, textScale, textAlign, idVec4( color.x, color.y, color.z, alpha ), textRect, wrap, -1, false, NULL, 0 );
	}
	dc->SetSpline( 0.0f, splinePoints );
}

void hhSplineWindow::WriteToSaveGame( idFile* savefile )
{
	idWindow::WriteToSaveGame( savefile );
	onStart.WriteToSaveGame( savefile );
	onCallReset.WriteToSaveGame( savefile );
	onCallEnable.WriteToSaveGame( savefile );
	onCallDisable.WriteToSaveGame( savefile );
	savefile->WriteFloat( startTime );
	savefile->WriteFloat( duration );
	savefile->WriteInt( trails );
	savefile->WriteInt( splinePoints );
	savefile->WriteBool( running );
	savefile->WriteBool( stopped );
}

void hhSplineWindow::ReadFromSaveGame( idFile* savefile )
{
	idWindow::ReadFromSaveGame( savefile );
	onStart.ReadFromSaveGame( savefile );
	onCallReset.ReadFromSaveGame( savefile );
	onCallEnable.ReadFromSaveGame( savefile );
	onCallDisable.ReadFromSaveGame( savefile );
	savefile->ReadFloat( startTime );
	savefile->ReadFloat( duration );
	savefile->ReadInt( trails );
	savefile->ReadInt( splinePoints );
	savefile->ReadBool( running );
	savefile->ReadBool( stopped );
}
