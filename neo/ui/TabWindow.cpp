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
#include "TabWindow.h"

/*
 * Prey (2006) retail GUI window, reconstructed from the retail Mac PREY i386 slice. Layout, defaults
 * and logic follow that code; the source is written from scratch. Member names are mine.
 * (Doom 3 GPL header above applies to the surrounding id Software code this file builds on.)
 */

void hhTabWindow::CommonInit() {
	buttonEdgeWidth = 0;
	buttonHoverMatColor = colorWhite;
	activeColor = colorWhite;
	seperatorLines.Zero();
	seperatorMargin = false;
}

hhTabWindow::hhTabWindow( idUserInterfaceLocal *g ) : idWindow( g ) {
	gui = g;
	CommonInit();
}

void hhTabWindow::SetDefaults() {
	idWindow::SetDefaults();

	seperatorMargin = false;
	seperatorLines.Zero();
	buttonHoverMatColor = colorWhite;
	activeColor = colorWhite;
	buttonEdgeWidth = 8;
	buttonLeftMat = "guis/assets/menu/tabedge.tga";
	buttonMiddleMat = "guis/assets/menu/tabstrip.tga";
	buttonRightMat = "";
	buttonActiveLeftMat = "guis/assets/menu/tabedgeactive.tga";
	buttonActiveMiddleMat = "guis/assets/menu/tabstripactive.tga";
	buttonActiveRightMat = "";
	textAlign = 1;
	textAligny = -3.0f;
	textScale = 0.33f;
	backColor = idVec4( 0.2f, 0.2f, 0.2f, 1.0f );
	matColor = idVec4( 1.0f, 1.0f, 1.0f, 1.0f );
	foreColor = idVec4( 1.0f, 1.0f, 1.0f, 1.0f );
	hoverColor = idVec4( 1.0f, 1.0f, 0.0f, 1.0f );
	textShadow = 1;
	text = "Not set";
}

bool hhTabWindow::ParseInternalVar( const char *_name, idParser *src ) {
	if ( idStr::Icmp( _name, "buttonEdgeWidth" ) == 0 ) {
		buttonEdgeWidth = src->ParseInt();
		return true;
	}
	idStr *str = NULL;
	if ( idStr::Icmp( _name, "buttonLeftMat" ) == 0 ) {
		str = &buttonLeftMat;
	} else if ( idStr::Icmp( _name, "buttonMiddleMat" ) == 0 ) {
		str = &buttonMiddleMat;
	} else if ( idStr::Icmp( _name, "buttonRightMat" ) == 0 ) {
		str = &buttonRightMat;
	} else if ( idStr::Icmp( _name, "buttonActiveLeftMat" ) == 0 ) {
		str = &buttonActiveLeftMat;
	} else if ( idStr::Icmp( _name, "buttonActiveMiddleMat" ) == 0 ) {
		str = &buttonActiveMiddleMat;
	} else if ( idStr::Icmp( _name, "buttonActiveRightMat" ) == 0 ) {
		str = &buttonActiveRightMat;
	}
	if ( str ) {
		ParseString( src, *str );
		return true;
	}
	if ( idStr::Icmp( _name, "activeColor" ) == 0 ) {
		ParseVec4( src, activeColor );
		return true;
	}
	if ( idStr::Icmp( _name, "hoverMatColor" ) == 0 ) {
		ParseVec4( src, buttonHoverMatColor );
		return true;
	}
	if ( idStr::Icmp( _name, "seperatorLines" ) == 0 ) {
		ParseVec4( src, seperatorLines );
		return true;
	}
	if ( idStr::Icmp( _name, "seperatorMargin" ) == 0 ) {
		seperatorMargin = src->ParseBool();
		return true;
	}
	return idWindow::ParseInternalVar( _name, src );
}

bool hhTabWindow::ParseInternalVar( const char *_name, idTokenParser *src ) {
	if ( idStr::Icmp( _name, "buttonEdgeWidth" ) == 0 ) {
		buttonEdgeWidth = src->ParseInt();
		return true;
	}
	idStr *str = NULL;
	if ( idStr::Icmp( _name, "buttonLeftMat" ) == 0 ) {
		str = &buttonLeftMat;
	} else if ( idStr::Icmp( _name, "buttonMiddleMat" ) == 0 ) {
		str = &buttonMiddleMat;
	} else if ( idStr::Icmp( _name, "buttonRightMat" ) == 0 ) {
		str = &buttonRightMat;
	} else if ( idStr::Icmp( _name, "buttonActiveLeftMat" ) == 0 ) {
		str = &buttonActiveLeftMat;
	} else if ( idStr::Icmp( _name, "buttonActiveMiddleMat" ) == 0 ) {
		str = &buttonActiveMiddleMat;
	} else if ( idStr::Icmp( _name, "buttonActiveRightMat" ) == 0 ) {
		str = &buttonActiveRightMat;
	}
	if ( str ) {
		ParseString( src, *str );
		return true;
	}
	if ( idStr::Icmp( _name, "activeColor" ) == 0 ) {
		ParseVec4( src, activeColor );
		return true;
	}
	if ( idStr::Icmp( _name, "hoverMatColor" ) == 0 ) {
		ParseVec4( src, buttonHoverMatColor );
		return true;
	}
	if ( idStr::Icmp( _name, "seperatorLines" ) == 0 ) {
		ParseVec4( src, seperatorLines );
		return true;
	}
	if ( idStr::Icmp( _name, "seperatorMargin" ) == 0 ) {
		seperatorMargin = src->ParseBool();
		return true;
	}
	return idWindow::ParseInternalVar( _name, src );
}

hhTabControlWindow *hhTabWindow::GetController() const {
	return dynamic_cast<hhTabControlWindow *>( parent );
}

/*
================
hhTabWindow::SetActive

Only the active tab is visible. When it becomes active after the gui has been parsed its onTabActivate
script is run and the commands it produced are queued on the gui.
================
*/
void hhTabWindow::SetActive( bool a ) {
	if ( ( bool )visible == a ) {
		return;
	}
	visible = a;
	if ( a && gui->GetDesktop()->IsParsed() && IsReallyVisible() ) {
		RunScript( ON_TABACTIVATE );
		if ( cmd.Length() ) {
			idStr &pend = gui->GetPendingCmd();
			if ( pend.Length() ) {
				pend += " ; ";
			}
			pend += cmd;
		}
	}
}

/*
================
hhTabWindow::DrawBackground

The tab's own background, then up to four one pixel separator lines around it
================
*/
void hhTabWindow::DrawBackground( const idRectangle &drawRect ) {
	idRectangle r = drawRect;
	idVec4 lineColor = colorWhite;

	idWindow::DrawBackground( r );

	hhTabControlWindow *controller = GetController();
	if ( controller ) {
		const idVec2 &m = controller->GetTabMargins();
		lineColor = controller->GetSepColor();
		if ( !seperatorMargin ) {
			if ( controller->IsHorizontal() ) {
				r.y += m.x;
				r.h -= m.x + m.y;
			} else {
				r.x += m.x;
				r.w -= m.x + m.y;
			}
		}
	}

	if ( seperatorLines[0] != 0.0f ) {
		dc->DrawFilledRect( r.x, r.y, 1.0f, r.h, lineColor );
	}
	if ( seperatorLines[1] != 0.0f ) {
		dc->DrawFilledRect( r.x + r.w - 1.0f, r.y, 1.0f, r.h, lineColor );
	}
	if ( seperatorLines[2] != 0.0f ) {
		dc->DrawFilledRect( r.x, r.y, r.w, 1.0f, lineColor );
	}
	if ( seperatorLines[3] != 0.0f ) {
		dc->DrawFilledRect( r.x, r.y + r.h - 1.0f, r.w, 1.0f, lineColor );
	}
}

/*
================
hhTabWindow::FillDictionaryWithButtonProperties

The button is created from this dictionary (as if its keys were a parsed buttonDef). Afterwards the
tab no longer shows the text itself.
================
*/
void hhTabWindow::FillDictionaryWithButtonProperties( idDict &dict ) {
	const idVec4 &mc = matColor;
	const idVec4 &fc = foreColor;
	const idVec4 &hc = hoverColor;
	const idVec4 &hm = buttonHoverMatColor;
	const idVec4 &ac = activeColor;

	dict.Set( "text", va( "\"%s\"", text.c_str() ) );
	dict.Set( "textalign", va( "%d", ( int )textAlign ) );
	dict.Set( "textalignx", va( "%.2f", textAlignx ) );
	dict.Set( "textaligny", va( "%.2f", textAligny ) );
	dict.Set( "textscale", va( "%.2f", ( float )textScale ) );
	dict.Set( "shadow", va( "%d", ( int )textShadow ) );
	dict.Set( "matcolor", va( "%.2f, %.2f, %.2f, %.2f", mc.x, mc.y, mc.z, mc.w ) );
	dict.Set( "forecolor", va( "%.2f, %.2f, %.2f, %.2f", fc.x, fc.y, fc.z, fc.w ) );
	dict.Set( "hovercolor", va( "%.2f, %.2f, %.2f, %.2f", hc.x, hc.y, hc.z, hc.w ) );
	dict.Set( "hovermatcolor", va( "%.2f, %.2f, %.2f, %.2f", hm.x, hm.y, hm.z, hm.w ) );
	dict.Set( "activeColor", va( "%.2f, %.2f, %.2f, %.2f", ac.x, ac.y, ac.z, ac.w ) );
	dict.Set( "shear", va( "%.2f, %.2f", shear.x(), shear.y() ) );
	dict.Set( "leftMat", va( "\"%s\"", buttonLeftMat.c_str() ) );
	dict.Set( "middleMat", va( "\"%s\"", buttonMiddleMat.c_str() ) );
	dict.Set( "activeLeftMat", va( "\"%s\"", buttonActiveLeftMat.c_str() ) );
	dict.Set( "activeMiddleMat", va( "\"%s\"", buttonActiveMiddleMat.c_str() ) );
	dict.Set( "edgeWidth", va( "%d", buttonEdgeWidth ) );
	if ( buttonRightMat.Length() ) {
		dict.Set( "rightMat", va( "\"%s\"", buttonRightMat.c_str() ) );
	}
	if ( buttonActiveRightMat.Length() ) {
		dict.Set( "activeRightMat", va( "\"%s\"", buttonActiveRightMat.c_str() ) );
	}
	hhTabControlWindow *controller = GetController();
	if ( controller ) {
		dict.Set( "horizontal", va( "%d", controller->IsHorizontal() ? 1 : 0 ) );
	}

	text = "";
	shear.Zero();
}
