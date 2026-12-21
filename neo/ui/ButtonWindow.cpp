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
 * Prey (2006) retail GUI window, reconstructed from the retail Mac PREY i386 slice. Layout, defaults
 * and logic follow that code; the source is written from scratch. Member names are mine.
 * (Doom 3 GPL header above applies to the surrounding id Software code this file builds on.)
 */
#include "precompiled.h"
#pragma hdrstop

#include "Window.h"
#include "UserInterfaceLocal.h"
#include "ButtonWindow.h"

void hhButtonWindow::CommonInit() {
	leftMat = middleMat = rightMat = NULL;
	leftHoverMat = middleHoverMat = rightHoverMat = NULL;
	edgeWidth = 12;
	hoverMatColor = colorWhite;
	hoverBorderColor = borderColor;
}

hhButtonWindow::hhButtonWindow( idUserInterfaceLocal *g ) : idWindow( g ) {
	gui = g;
	CommonInit();
}

void hhButtonWindow::SetDefaults() {
	idWindow::SetDefaults();
	edgeWidth = 12;
}

idWinVar *hhButtonWindow::GetWinVarByName( const char *_name, bool fixup, drawWin_t **owner ) {
	if ( idStr::Icmp( _name, "hoverMatColor" ) == 0 ) {
		return &hoverMatColor;
	}
	return idWindow::GetWinVarByName( _name, fixup, owner );
}

bool hhButtonWindow::ParseInternalVar( const char *_name, idParser *src ) {
	// (retail loads the materials with FindMaterial and sets their sort to SS_GUI; only the
	//  right and rightHover materials are skipped when the name is empty)
	if ( idStr::Icmp( _name, "edgeWidth" ) == 0 ) {
		edgeWidth = src->ParseInt();
		return true;
	}
	const idMaterial **mat = NULL;
	bool skipEmpty = false;
	if ( idStr::Icmp( _name, "leftMat" ) == 0 ) {
		mat = &leftMat;
	} else if ( idStr::Icmp( _name, "middleMat" ) == 0 ) {
		mat = &middleMat;
	} else if ( idStr::Icmp( _name, "rightMat" ) == 0 ) {
		mat = &rightMat;
		skipEmpty = true;
	} else if ( idStr::Icmp( _name, "leftHoverMat" ) == 0 ) {
		mat = &leftHoverMat;
	} else if ( idStr::Icmp( _name, "middleHoverMat" ) == 0 ) {
		mat = &middleHoverMat;
	} else if ( idStr::Icmp( _name, "rightHoverMat" ) == 0 ) {
		mat = &rightHoverMat;
		skipEmpty = true;
	}
	if ( mat ) {
		idStr str;
		ParseString( src, str );
		if ( !skipEmpty || str.Length() ) {
			*mat = declManager->FindMaterial( str, true );
			const_cast<idMaterial *>( *mat )->SetSort( SS_GUI );
		}
		return true;
	}
	if ( idStr::Icmp( _name, "hoverMatColor" ) == 0 ) {
		idVec4 v;
		ParseVec4( src, v );
		hoverMatColor = v;
		return true;
	}
	if ( idStr::Icmp( _name, "hoverBorderColor" ) == 0 ) {
		ParseVec4( src, hoverBorderColor );
		return true;
	}
	return idWindow::ParseInternalVar( _name, src );
}

bool hhButtonWindow::ParseInternalVar( const char *_name, idTokenParser *src ) {
	// (retail loads the materials with FindMaterial and sets their sort to SS_GUI; only the
	//  right and rightHover materials are skipped when the name is empty)
	if ( idStr::Icmp( _name, "edgeWidth" ) == 0 ) {
		edgeWidth = src->ParseInt();
		return true;
	}
	const idMaterial **mat = NULL;
	bool skipEmpty = false;
	if ( idStr::Icmp( _name, "leftMat" ) == 0 ) {
		mat = &leftMat;
	} else if ( idStr::Icmp( _name, "middleMat" ) == 0 ) {
		mat = &middleMat;
	} else if ( idStr::Icmp( _name, "rightMat" ) == 0 ) {
		mat = &rightMat;
		skipEmpty = true;
	} else if ( idStr::Icmp( _name, "leftHoverMat" ) == 0 ) {
		mat = &leftHoverMat;
	} else if ( idStr::Icmp( _name, "middleHoverMat" ) == 0 ) {
		mat = &middleHoverMat;
	} else if ( idStr::Icmp( _name, "rightHoverMat" ) == 0 ) {
		mat = &rightHoverMat;
		skipEmpty = true;
	}
	if ( mat ) {
		idStr str;
		ParseString( src, str );
		if ( !skipEmpty || str.Length() ) {
			*mat = declManager->FindMaterial( str, true );
			const_cast<idMaterial *>( *mat )->SetSort( SS_GUI );
		}
		return true;
	}
	if ( idStr::Icmp( _name, "hoverMatColor" ) == 0 ) {
		idVec4 v;
		ParseVec4( src, v );
		hoverMatColor = v;
		return true;
	}
	if ( idStr::Icmp( _name, "hoverBorderColor" ) == 0 ) {
		ParseVec4( src, hoverBorderColor );
		return true;
	}
	return idWindow::ParseInternalVar( _name, src );
}

/*
================
hhButtonWindow::IsHovered

hover is set by the parent while the cursor is over this window
================
*/
bool hhButtonWindow::IsHovered() {
	return hover && !noEvents && Contains( gui->CursorX(), gui->CursorY() );
}

/*
================
hhButtonWindow::DrawBackground

The normal background, then the middle, left and right materials. Over the button the hover colour
and (when set) the hover materials replace the normal ones. A missing right material is the left one
mirrored.
================
*/
void hhButtonWindow::DrawBackground( const idRectangle &r ) {
	const float edge = ( float )edgeWidth;
	const float middleW = -2.0f * edge + r.w;
	const idMaterial *left = leftMat;
	const idMaterial *middle = middleMat;
	const idMaterial *right = rightMat;
	idVec4 color = matColor;

	if ( IsHovered() ) {
		color = hoverMatColor;
		if ( leftHoverMat ) {
			left = leftHoverMat;
		}
		if ( middleHoverMat ) {
			middle = middleHoverMat;
		}
		right = rightHoverMat ? rightHoverMat : rightMat;
	}

	if ( backColor.w() ) {
		dc->DrawFilledRect( r.x, r.y, r.w, r.h, backColor );
	}

	if ( background && color.w ) {
		float scalex, scaley;
		if ( flags & WIN_NATURALMAT ) {
			scalex = r.w / background->GetImageWidth();
			scaley = r.h / background->GetImageHeight();
		} else {
			scalex = matScalex;
			scaley = matScaley;
		}
		dc->DrawMaterial( r.x, r.y, r.w, r.h, background, color, scalex, scaley );
	}

	if ( middle ) {
		dc->DrawMaterial( r.x + edge, r.y, middleW, r.h, middle, color, 1.0f, 1.0f );
	}
	if ( left ) {
		dc->DrawMaterial( r.x, r.y, edge, r.h, left, color, 1.0f, 1.0f );
	}
	if ( right ) {
		dc->DrawMaterial( r.x + edge + middleW, r.y, edge, r.h, right, color, 1.0f, 1.0f );
	} else if ( left ) {
		dc->DrawMaterial( r.x + edge + middleW, r.y, -edge, r.h, left, color, 1.0f, 1.0f );
	}
}

/*
================
hhButtonWindow::DrawBorderAndCaption
================
*/
void hhButtonWindow::DrawBorderAndCaption( const idRectangle &r ) {
	idVec4 color = borderColor;
	if ( IsHovered() ) {
		color = hoverBorderColor;
	}
	if ( ( flags & WIN_BORDER ) && borderSize && color.w ) {
		dc->DrawRect( r.x, r.y, r.w, r.h, borderSize, color );
	}
}

/*
================
hhButtonWindow::Draw

The text is drawn in the hover colour while the cursor is over the button or the button has focus.
================
*/
void hhButtonWindow::Draw( int time, float x, float y ) {
	idVec4 savedColor = foreColor;
	idVec4 color = foreColor;

	if ( !IsHovered() ) {
		hover = false;
	} else {
		color = hoverColor;
	}
	if ( flags & WIN_FOCUS ) {
		color = hoverColor;
	}

	foreColor = color;
	idWindow::Draw( time, x, y );
	foreColor = savedColor;
}
