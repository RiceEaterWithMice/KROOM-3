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
#include "TabWindow.h"
#include "TabButtonWindow.h"
#include "TabControlWindow.h"

/*
 * Prey (2006) retail GUI window, reconstructed from the retail Mac PREY i386 slice. Layout, defaults
 * and logic follow that code; the source is written from scratch. Member names are mine.
 * (Doom 3 GPL header above applies to the surrounding id Software code this file builds on.)
 */

void hhTabControlWindow::CommonInit() {
	tabWidth = 10.0f;
	tabHeight = 20;
	sepColor = colorWhite;
	horizontal = false;
	tabMargins.Zero();
}

hhTabControlWindow::hhTabControlWindow( idUserInterfaceLocal *g ) : idWindow( g ) {
	gui = g;
	CommonInit();
}

void hhTabControlWindow::SetDefaults() {
	// retail: empty
}

idWinVar *hhTabControlWindow::GetWinVarByName( const char *_name, bool fixup, drawWin_t **owner ) {
	if ( idStr::Icmp( _name, "activeTab" ) == 0 ) {
		return &activeTab;
	}
	return idWindow::GetWinVarByName( _name, fixup, owner );
}

bool hhTabControlWindow::ParseInternalVar( const char *_name, idParser *src ) {
	if ( idStr::Icmp( _name, "tabMargins" ) == 0 ) {
		tabMargins.x = src->ParseFloat();
		src->ExpectTokenString( "," );
		tabMargins.y = src->ParseFloat();
		return true;
	}
	if ( idStr::Icmp( _name, "horizontal" ) == 0 ) {
		horizontal = src->ParseBool();
		return true;
	}
	if ( idStr::Icmp( _name, "tabHeight" ) == 0 ) {
		tabHeight = src->ParseInt();
		return true;
	}
	if ( idStr::Icmp( _name, "activetab" ) == 0 ) {
		activeTab = src->ParseInt();
		return true;
	}
	if ( idStr::Icmp( _name, "sepcolor" ) == 0 ) {
		ParseVec4( src, sepColor );
		return true;
	}
	return idWindow::ParseInternalVar( _name, src );
}

bool hhTabControlWindow::ParseInternalVar( const char *_name, idTokenParser *src ) {
	if ( idStr::Icmp( _name, "tabMargins" ) == 0 ) {
		tabMargins.x = src->ParseFloat();
		src->ExpectTokenString( "," );
		tabMargins.y = src->ParseFloat();
		return true;
	}
	if ( idStr::Icmp( _name, "horizontal" ) == 0 ) {
		horizontal = src->ParseBool();
		return true;
	}
	if ( idStr::Icmp( _name, "tabHeight" ) == 0 ) {
		tabHeight = src->ParseInt();
		return true;
	}
	if ( idStr::Icmp( _name, "activetab" ) == 0 ) {
		activeTab = src->ParseInt();
		return true;
	}
	if ( idStr::Icmp( _name, "sepcolor" ) == 0 ) {
		ParseVec4( src, sepColor );
		return true;
	}
	return idWindow::ParseInternalVar( _name, src );
}

/*
================
hhTabControlWindow::CalculateTabWidth

Every tab button gets an equal share of the rect (its height when horizontal) less the margins.
================
*/
void hhTabControlWindow::CalculateTabWidth( const idRectangle &r ) {
	int n = tabs.Num();
	if ( n ) {
		float len = horizontal ? r.h : r.w;
		tabWidth = ( len - ( tabMargins.x + tabMargins.y ) ) / n;
	}
}

/*
================
hhTabControlWindow::GetButtonRect

Rect of a tab button inside the control, in the control's own coordinates
================
*/
idRectangle hhTabControlWindow::GetButtonRect( const idWindow *button ) const {
	int idx = -1;
	for ( int i = 0; i < buttons.Num(); i++ ) {
		if ( buttons[i] == button ) {
			idx = i;
			break;
		}
	}
	const float pos = idx * tabWidth + tabMargins.x;
	if ( horizontal ) {
		return idRectangle( 1.0f, pos, ( float )tabHeight, tabWidth );
	}
	return idRectangle( pos, 1.0f, tabWidth, ( float )tabHeight );
}

void hhTabControlWindow::ActivateTab( int n ) {
	// retail clamp: negative becomes 0, then at most the last tab (-1 when there are none)
	int num = tabs.Num();
	if ( n < 0 ) {
		n = 0;
	}
	if ( n > num - 1 ) {
		n = num - 1;
	}
	activeTab = n;	// idWinInt, writes the gui dictionary itself
	for ( int i = 0; i < num; i++ ) {
		tabs[i]->SetActive( i == n );
		if ( i < buttons.Num() ) {
			buttons[i]->SetActive( i == n );
		}
	}
}

void hhTabControlWindow::PostParse() {
	idWindow::PostParse();
	ActivateTab( activeTab );
}

void hhTabControlWindow::HandleBuddyUpdate( idWindow *buddy ) {
	int idx = 0;
	for ( int i = 0; i < buttons.Num(); i++ ) {
		if ( buttons[i] == buddy ) {
			idx = i;
			break;
		}
	}
	ActivateTab( idx );
}

void hhTabControlWindow::DrawBackground( const idRectangle &drawRect ) {
	idWindow::DrawBackground( drawRect );
	CalculateTabWidth( rect );
	ActivateTab( activeTab );
}

/*
================
hhTabControlWindow::RegisterTab

Called by the parser after a tabDef was parsed into this window. Creates the button that selects the
tab and hands it the tab's text and colours through a dictionary.
================
*/
void hhTabControlWindow::RegisterTab( hhTabWindow *tab ) {
	tabs.Append( tab );

	hhTabButtonWindow *button = new( TAG_OLD_UI ) hhTabButtonWindow( gui );
	AddChild( button );
	button->SetParent( this );

	drawWin_t dwt;
	dwt.simp = NULL;
	dwt.win = button;
	drawWindows.Append( dwt );
	buttons.Append( button );

	idDict dict;
	tab->FillDictionaryWithButtonProperties( dict );
	button->UpdateFromDictionary( dict );
	dict.Clear();
}
