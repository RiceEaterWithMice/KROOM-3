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
#ifndef __TABWINDOW_H__
#define __TABWINDOW_H__

class hhTabControlWindow;

/*
 * Prey (2006) retail GUI window, reconstructed from the retail Mac PREY i386 slice. Layout, defaults
 * and logic follow that code; the source is written from scratch. Member names are mine.
 * (Doom 3 GPL header above applies to the surrounding id Software code this file builds on.)
 */

/*
 * tabDef
 * One page of a tabContainerDef. The tab itself only draws its background and separator lines; the
 * text and button looks it is given are passed to the button the control creates for it.
 */
class hhTabWindow : public idWindow {
public:
	hhTabWindow( idUserInterfaceLocal *gui );

	virtual void		SetDefaults();
	virtual void		DrawBackground( const idRectangle &drawRect );

	void				SetActive( bool a );
	void				FillDictionaryWithButtonProperties( idDict &dict );

protected:
	virtual bool		ParseInternalVar( const char *name, idParser *src );
	virtual bool		ParseInternalVar( const char *name, idTokenParser *src );

private:
	void				CommonInit();
	hhTabControlWindow *GetController() const;

	idStr				buttonLeftMat;
	idStr				buttonMiddleMat;
	idStr				buttonRightMat;
	idStr				buttonActiveLeftMat;
	idStr				buttonActiveMiddleMat;
	idStr				buttonActiveRightMat;
	int					buttonEdgeWidth;
	idVec4				buttonHoverMatColor;	// hoverMatColor
	idVec4				activeColor;
	idVec4				seperatorLines;			// left, right, top, bottom separator line on/off
	bool				seperatorMargin;		// lines ignore the control's tab margins
};

#endif // __TABWINDOW_H__
