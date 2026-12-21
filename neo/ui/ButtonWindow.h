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

#ifndef __BUTTONWINDOW_H__
#define __BUTTONWINDOW_H__

/*
 * Prey (2006) retail buttonDef, reconstructed from the retail Mac PREY i386 slice.
 * Left / middle / right materials drawn over the normal background, with a rollover set of
 * materials, colour and border colour used while the cursor is over the button.
 */
class hhButtonWindow : public idWindow {
public:
	hhButtonWindow( idUserInterfaceLocal *gui );

	virtual idWinVar *	GetWinVarByName( const char *_name, bool winLookup = false, drawWin_t **owner = NULL );
	virtual void		SetDefaults();
	virtual void		Draw( int time, float x, float y );
	virtual void		DrawBackground( const idRectangle &drawRect );
	virtual void		DrawBorderAndCaption( const idRectangle &drawRect );

protected:
	virtual bool		ParseInternalVar( const char *name, idParser *src );
	virtual bool		ParseInternalVar( const char *name, idTokenParser *src );
	void				CommonInit();
	bool				IsHovered();

	const idMaterial *	leftMat;			// leftMat
	const idMaterial *	middleMat;			// middleMat
	const idMaterial *	rightMat;			// rightMat, the mirrored left material when unset
	const idMaterial *	leftHoverMat;		// leftHoverMat
	const idMaterial *	middleHoverMat;		// middleHoverMat
	const idMaterial *	rightHoverMat;		// rightHoverMat
	int					edgeWidth;			// edgeWidth, default 12 (set by SetDefaults)
	idVec4				hoverBorderColor;	// hoverBorderColor, starts as the border colour
};

#endif // __BUTTONWINDOW_H__
