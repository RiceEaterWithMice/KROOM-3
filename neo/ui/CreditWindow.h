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

#ifndef __CREDITWINDOW_H__
#define __CREDITWINDOW_H__

#include "SplineWindow.h"

/*
 * creditDef
 *  A spline text window that tracks the "Enable" / "Disable" named events and restarts its
 *  time line while it is on screen above y = 350.
 */
class hhCreditWindow : public hhSplineWindow {
public:
	hhCreditWindow( idUserInterfaceLocal* gui );

	virtual void		Redraw( float x, float y, bool hud );
	virtual void		RunNamedEvent( const char* eventName );
	virtual void		WriteToSaveGame( idFile* savefile );
	virtual void		ReadFromSaveGame( idFile* savefile );

private:
	void				CommonInit();

	bool				creditActive;
};

#endif // __CREDITWINDOW_H__
