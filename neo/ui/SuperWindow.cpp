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
#include "SuperWindow.h"

void hhSuperWindow::CommonInit() {
	cornerMat = NULL;
	topMat = NULL;
	leftMat = NULL;
	cornerSize[0] = cornerSize[1] = 10;
	edgeSize[0] = edgeSize[1] = 2;
	margins.Zero();
}

hhSuperWindow::hhSuperWindow( idUserInterfaceLocal *g ) : idWindow( g ) {
	gui = g;
	CommonInit();
}

bool hhSuperWindow::ParseInternalVar( const char *_name, idParser *src ) {
	if ( idStr::Icmp( _name, "cornerSize" ) == 0 ) {
		cornerSize[0] = src->ParseInt();
		src->ExpectTokenString( "," );
		cornerSize[1] = src->ParseInt();
		return true;
	}
	if ( idStr::Icmp( _name, "edgeSize" ) == 0 ) {
		edgeSize[0] = src->ParseInt();
		src->ExpectTokenString( "," );
		edgeSize[1] = src->ParseInt();
		return true;
	}
	if ( idStr::Icmp( _name, "margins" ) == 0 ) {
		ParseVec4( src, margins );
		return true;
	}
	if ( idStr::Icmp( _name, "cornerMat" ) == 0 ) {
		idStr str;
		ParseString( src, str );
		cornerMat = declManager->FindMaterial( str, true );
		const_cast<idMaterial *>( cornerMat )->SetSort( SS_GUI );
		return true;
	}
	if ( idStr::Icmp( _name, "topMat" ) == 0 ) {
		idStr str;
		ParseString( src, str );
		topMat = declManager->FindMaterial( str, true );
		const_cast<idMaterial *>( topMat )->SetSort( SS_GUI );
		return true;
	}
	if ( idStr::Icmp( _name, "leftMat" ) == 0 ) {
		idStr str;
		ParseString( src, str );
		leftMat = declManager->FindMaterial( str, true );
		const_cast<idMaterial *>( leftMat )->SetSort( SS_GUI );
		return true;
	}
	return idWindow::ParseInternalVar( _name, src );
}

bool hhSuperWindow::ParseInternalVar( const char *_name, idTokenParser *src ) {
	if ( idStr::Icmp( _name, "cornerSize" ) == 0 ) {
		cornerSize[0] = src->ParseInt();
		src->ExpectTokenString( "," );
		cornerSize[1] = src->ParseInt();
		return true;
	}
	if ( idStr::Icmp( _name, "edgeSize" ) == 0 ) {
		edgeSize[0] = src->ParseInt();
		src->ExpectTokenString( "," );
		edgeSize[1] = src->ParseInt();
		return true;
	}
	if ( idStr::Icmp( _name, "margins" ) == 0 ) {
		ParseVec4( src, margins );
		return true;
	}
	if ( idStr::Icmp( _name, "cornerMat" ) == 0 ) {
		idStr str;
		ParseString( src, str );
		cornerMat = declManager->FindMaterial( str, true );
		const_cast<idMaterial *>( cornerMat )->SetSort( SS_GUI );
		return true;
	}
	if ( idStr::Icmp( _name, "topMat" ) == 0 ) {
		idStr str;
		ParseString( src, str );
		topMat = declManager->FindMaterial( str, true );
		const_cast<idMaterial *>( topMat )->SetSort( SS_GUI );
		return true;
	}
	if ( idStr::Icmp( _name, "leftMat" ) == 0 ) {
		idStr str;
		ParseString( src, str );
		leftMat = declManager->FindMaterial( str, true );
		const_cast<idMaterial *>( leftMat )->SetSort( SS_GUI );
		return true;
	}
	return idWindow::ParseInternalVar( _name, src );
}

/*
================
hhSuperWindow::Draw

Retail draws nothing here (the frame is part of DrawBackground and a super window has no text).
================
*/
void hhSuperWindow::Draw( int time, float x, float y ) {
}

/*
================
hhSuperWindow::DrawBackground
================
*/
void hhSuperWindow::DrawBackground( const idRectangle &r ) {
	// the plain background is inset by the margins
	idRectangle inner = r;
	inner.x += margins[0];
	inner.y += margins[2];
	inner.w -= margins[0] + margins[1];
	inner.h -= margins[2] + margins[3];
	idWindow::DrawBackground( inner );

	const int csx = idMath::Abs( cornerSize[0] );
	const int csy = idMath::Abs( cornerSize[1] );
	const int esx = idMath::Abs( edgeSize[0] );
	const float aF = ( float )csx;
	const float bF = ( float )csy;

	if ( cornerMat ) {
		if ( r.h > bF ) {
			// top left and top right (mirrored)
			dc->DrawMaterial( r.x, r.y, ( float )cornerSize[0], ( float )cornerSize[1], cornerMat, colorWhite, 1.0f, 1.0f );
			dc->DrawMaterial( r.x + r.w - aF, r.y, ( float )-cornerSize[0], ( float )cornerSize[1], cornerMat, colorWhite, 1.0f, 1.0f );
		}
		// bottom left (flipped) and bottom right (flipped both ways)
		dc->DrawMaterial( r.x, r.y + r.h - bF, ( float )cornerSize[0], ( float )-cornerSize[1], cornerMat, colorWhite, 1.0f, 1.0f );
		dc->DrawMaterial( r.x + r.w - aF, r.y + r.h - bF, ( float )-cornerSize[0], ( float )-cornerSize[1], cornerMat, colorWhite, 1.0f, 1.0f );
	}

	// the side strips are tiled using the height / width of the corner material
	if ( topMat && cornerMat ) {
		const float sy = r.h / ( float )cornerMat->GetImageHeight();
		if ( r.h > bF ) {
			const float h = r.h - 2.0f * bF;
			dc->DrawMaterial( r.x, r.y + bF, ( float )edgeSize[0], h, topMat, colorWhite, 1.0f, sy );
			dc->DrawMaterial( r.x + r.w - ( float )esx, r.y + bF, ( float )-edgeSize[0], h, topMat, colorWhite, 1.0f, sy );
		}
	}

	if ( leftMat && cornerMat ) {
		const float sx = r.w / ( float )cornerMat->GetImageWidth();
		const float w = r.w - 2.0f * aF;
		if ( r.h > bF ) {
			dc->DrawMaterial( r.x + aF, r.y, w, ( float )edgeSize[1], leftMat, colorWhite, sx, 1.0f );
		}
		dc->DrawMaterial( r.x + aF, r.y + r.h - ( float )edgeSize[1], w, ( float )-edgeSize[1], leftMat, colorWhite, sx, 1.0f );
	}
}
