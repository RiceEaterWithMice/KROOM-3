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

#ifndef __SPLINEWINDOW_H__
#define __SPLINEWINDOW_H__

/*
 * splineDef
 *  Text that streams in along a spline with a fading trail.
 *  Signal vars (bool, set from scripts, consumed in Redraw):
 *    onStart         start the spline-in (if splineIn is set)
 *    onCallReset     run named event "Reset" on the desktop
 *    onCallEnable    run named event "Enable" on the desktop
 *    onCallDisable   run named event "Disable" on the desktop
 *  Parsed vars: duration (ms, default 1000), trailOffset (default 0.01), trails (1..1000,
 *  default 10), splinePoints (3..100, default 5). splineIn is the base idWindow var.
 *  Only the window side is implemented: the text is drawn once per trail with the spline
 *  parameter set on the device context (see idDeviceContext::SetSpline).
 */
class hhSplineWindow : public idWindow {
public:
	hhSplineWindow( idUserInterfaceLocal* gui );
	virtual ~hhSplineWindow();

	virtual void		Redraw( float x, float y, bool hud );
	virtual void		Draw( int time, float x, float y );
	virtual idWinVar*	GetWinVarByName( const char* _name, bool winLookup = false, drawWin_t** owner = NULL );
	virtual void		WriteToSaveGame( idFile* savefile );
	virtual void		ReadFromSaveGame( idFile* savefile );

	virtual void		SetDefaults();
	void				StartSplineIn();
	void				StopSpline();
	virtual void		ResetSpline();

protected:
	virtual bool		ParseInternalVar( const char* name, idParser* src );
	virtual bool		ParseInternalVar( const char* name, idTokenParser* src );
	void				CommonInit();
	void				UpdateCalls();

	idWinBool			onStart;
	idWinBool			onCallReset;
	idWinBool			onCallEnable;
	idWinBool			onCallDisable;

	float				startTime;
	float				duration;
	int					trails;
	int					splinePoints;
	bool				running;
	bool				stopped;
};

#endif // __SPLINEWINDOW_H__
