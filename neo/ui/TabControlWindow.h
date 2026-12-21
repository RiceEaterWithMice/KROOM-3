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
#ifndef __TABCONTROLWINDOW_H__
#define __TABCONTROLWINDOW_H__

class hhTabWindow;
class hhTabButtonWindow;

/*
 * Prey (2006) retail GUI window, reconstructed from the retail Mac PREY i386 slice. Layout, defaults
 * and logic follow that code; the source is written from scratch. Member names are mine.
 * (Doom 3 GPL header above applies to the surrounding id Software code this file builds on.)
 */

/*
 * tabContainerDef (retail class hhTabControlWindow)
 * Owns the tabDef children and one button per tab. Only the active tab is visible.
 */
class hhTabControlWindow : public idWindow {
public:
	hhTabControlWindow( idUserInterfaceLocal *gui );

	virtual idWinVar *	GetWinVarByName( const char *_name, bool winLookup = false, drawWin_t **owner = NULL );
	virtual void		SetDefaults();
	virtual void		PostParse();
	virtual void		DrawBackground( const idRectangle &drawRect );
	virtual void		HandleBuddyUpdate( idWindow *buddy );

	void				RegisterTab( hhTabWindow *tab );
	void				ActivateTab( int n );
	void				CalculateTabWidth( const idRectangle &r );
	idRectangle			GetButtonRect( const idWindow *button ) const;

	const idVec4 &		GetSepColor() const { return sepColor; }
	const idVec2 &		GetTabMargins() const { return tabMargins; }
	bool				IsHorizontal() const { return horizontal; }

protected:
	virtual bool		ParseInternalVar( const char *name, idParser *src );
	virtual bool		ParseInternalVar( const char *name, idTokenParser *src );

private:
	void				CommonInit();

	float				tabWidth;		// width (height when horizontal) of one tab button
	int					tabHeight;		// tabHeight
	idWinInt			activeTab;		// activeTab
	idList<hhTabWindow *, TAG_OLD_UI>		tabs;
	idList<hhTabButtonWindow *, TAG_OLD_UI>	buttons;
	idVec4				sepColor;		// sepColor
	bool				horizontal;		// horizontal, the buttons are stacked vertically
	idVec2				tabMargins;		// tabMargins
};

#endif // __TABCONTROLWINDOW_H__
