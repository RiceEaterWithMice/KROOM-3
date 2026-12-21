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
#include "precompiled.h"
#pragma hdrstop

#include "Window.h"
#include "UserInterfaceLocal.h"
#include "TabControlWindow.h"
#include "TabButtonWindow.h"

/*
 * Prey (2006) retail GUI window, reconstructed from the retail Mac PREY i386 slice. Layout, defaults
 * and logic follow that code; the source is written from scratch. Member names are mine.
 * (Doom 3 GPL header above applies to the surrounding id Software code this file builds on.)
 */

void hhTabButtonWindow::CommonInit() {
	activeLeftMat = activeMiddleMat = activeRightMat = NULL;
	activeColor = colorWhite;
	active = false;
	horizontal = false;
}

hhTabButtonWindow::hhTabButtonWindow( idUserInterfaceLocal *g ) : hhButtonWindow( g ) {
	gui = g;
	CommonInit();
}

hhTabControlWindow *hhTabButtonWindow::GetController() const {
	return dynamic_cast<hhTabControlWindow *>( parent );
}

void hhTabButtonWindow::SetDefaults() {
	backColor.Zero();	// retail: nothing else, not even the base defaults
}

bool hhTabButtonWindow::ParseInternalVar( const char *_name, idParser *src ) {
	const idMaterial **mat = NULL;
	if ( idStr::Icmp( _name, "activeLeftMat" ) == 0 ) {
		mat = &activeLeftMat;
	} else if ( idStr::Icmp( _name, "activeRightMat" ) == 0 ) {
		mat = &activeRightMat;
	} else if ( idStr::Icmp( _name, "activeMiddleMat" ) == 0 ) {
		mat = &activeMiddleMat;
	}
	if ( mat ) {
		idStr str;
		ParseString( src, str );
		// the right material is skipped when its name is empty
		if ( mat != &activeRightMat || str.Length() ) {
			*mat = declManager->FindMaterial( str, true );
			const_cast<idMaterial *>( *mat )->SetSort( SS_GUI );
		}
		return true;
	}
	if ( idStr::Icmp( _name, "activeColor" ) == 0 ) {
		ParseVec4( src, activeColor );
		return true;
	}
	if ( idStr::Icmp( _name, "horizontal" ) == 0 ) {
		horizontal = src->ParseBool();
		return true;
	}
	return hhButtonWindow::ParseInternalVar( _name, src );
}

bool hhTabButtonWindow::ParseInternalVar( const char *_name, idTokenParser *src ) {
	const idMaterial **mat = NULL;
	if ( idStr::Icmp( _name, "activeLeftMat" ) == 0 ) {
		mat = &activeLeftMat;
	} else if ( idStr::Icmp( _name, "activeRightMat" ) == 0 ) {
		mat = &activeRightMat;
	} else if ( idStr::Icmp( _name, "activeMiddleMat" ) == 0 ) {
		mat = &activeMiddleMat;
	}
	if ( mat ) {
		idStr str;
		ParseString( src, str );
		// the right material is skipped when its name is empty
		if ( mat != &activeRightMat || str.Length() ) {
			*mat = declManager->FindMaterial( str, true );
			const_cast<idMaterial *>( *mat )->SetSort( SS_GUI );
		}
		return true;
	}
	if ( idStr::Icmp( _name, "activeColor" ) == 0 ) {
		ParseVec4( src, activeColor );
		return true;
	}
	if ( idStr::Icmp( _name, "horizontal" ) == 0 ) {
		horizontal = src->ParseBool();
		return true;
	}
	return hhButtonWindow::ParseInternalVar( _name, src );
}

/*
================
hhTabButtonWindow::RunScript

Pressing the button (onAction) tells the control to activate the matching tab
================
*/
bool hhTabButtonWindow::RunScript( int n ) {
	if ( n == ON_ACTION ) {
		hhTabControlWindow *controller = GetController();
		if ( controller ) {
			controller->HandleBuddyUpdate( this );
		}
	}
	return idWindow::RunScript( n );
}

/*
================
hhTabButtonWindow::Redraw

The control decides where the button goes
================
*/
void hhTabButtonWindow::Redraw( float x, float y, bool hud ) {
	hhTabControlWindow *controller = GetController();
	if ( controller ) {
		rect = controller->GetButtonRect( this );
	}
	idWindow::Redraw( x, y, hud );
}

/*
================
hhTabButtonWindow::Draw

The text colour is the active colour for the active tab, otherwise the hover colour while hovered
or focused.
================
*/
void hhTabButtonWindow::Draw( int time, float x, float y ) {
	idVec4 savedColor = foreColor;
	idVec4 color = foreColor;

	if ( hover && !noEvents && Contains( gui->CursorX(), gui->CursorY() ) ) {
		color = hoverColor;
	} else {
		hover = false;
	}
	if ( flags & WIN_FOCUS ) {
		color = hoverColor;
	}
	if ( active ) {
		color = activeColor;
	}

	foreColor = color;
	idWindow::Draw( time, x, y );
	foreColor = savedColor;
}

void hhTabButtonWindow::DrawBackground( const idRectangle &r ) {
	idWindow::DrawBackground( r );

	const float edge = ( float )edgeWidth;
	const idMaterial *left = leftMat;
	const idMaterial *middle = middleMat;
	const idMaterial *right = rightMat;
	if ( active ) {
		if ( activeLeftMat ) {
			left = activeLeftMat;
		}
		if ( activeMiddleMat ) {
			middle = activeMiddleMat;
		}
		right = activeRightMat ? activeRightMat : rightMat;
	}

	idVec4 color = matColor;
	if ( !active && hover && !noEvents && Contains( gui->CursorX(), gui->CursorY() ) ) {
		color = hoverMatColor;
	}

	if ( horizontal ) {
		// stacked vertically: top edge, middle, bottom edge
		const float mid = -2.0f * edge + r.h;
		if ( middle ) {
			dc->DrawMaterial( r.x, r.y + edge, r.w, mid, middle, color, 1.0f, 1.0f );
		}
		if ( left ) {
			dc->DrawMaterial( r.x, r.y, r.w, edge, left, color, 1.0f, 1.0f );
		}
		if ( right ) {
			dc->DrawMaterial( r.x, r.y + edge + mid, r.w, edge, right, color, 1.0f, 1.0f );
		} else if ( left ) {
			dc->DrawMaterial( r.x, r.y + edge + mid, r.w, -edge, left, color, 1.0f, 1.0f );
		}
	} else {
		const float mid = -2.0f * edge + r.w;
		if ( middle ) {
			dc->DrawMaterial( r.x + edge, r.y, mid, r.h, middle, color, 1.0f, 1.0f );
		}
		if ( left ) {
			dc->DrawMaterial( r.x, r.y, edge, r.h, left, color, 1.0f, 1.0f );
		}
		if ( right ) {
			dc->DrawMaterial( r.x + edge + mid, r.y, edge, r.h, right, color, 1.0f, 1.0f );
		} else if ( left ) {
			dc->DrawMaterial( r.x + edge + mid, r.y, -edge, r.h, left, color, 1.0f, 1.0f );
		}
	}

	if ( !active ) {
		hhTabControlWindow *controller = GetController();
		const idVec4 &sep = controller ? controller->GetSepColor() : colorWhite;
		if ( horizontal ) {
			dc->DrawFilledRect( r.x + r.w - 1.0f, r.y, 1.0f, r.h, sep );
		} else {
			dc->DrawFilledRect( r.x, r.y + r.h - 1.0f, r.w, 1.0f, sep );
		}
	}
}
