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

#ifndef __CREDITWINDOW_H__
#define __CREDITWINDOW_H__

#include "SplineWindow.h"

/*
 * creditDef (retail: hhCreditWindow : hhSplineWindow)
 *  Retail overrides ResetSpline, RunNamedEvent and the save game functions.
 *  GUESS: the credit window keeps its own run state across save games and forwards the
 *  named events "creditsStart" / "creditsStop" to the spline start / stop.
 */
class hhCreditWindow : public hhSplineWindow {
public:
	hhCreditWindow( idUserInterfaceLocal* gui );

	virtual void		RunNamedEvent( const char* eventName );
	virtual void		ResetSpline();
	virtual void		WriteToSaveGame( idFile* savefile );
	virtual void		ReadFromSaveGame( idFile* savefile );

private:
	void				CommonInit();

	int					resetCount;
};

#endif // __CREDITWINDOW_H__
