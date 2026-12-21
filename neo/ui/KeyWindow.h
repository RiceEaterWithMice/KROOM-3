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
 * (hhKeyWindow, base idWindow). Layout, defaults and logic follow that code; the source is
 * written from scratch. Member names are mine.
 */

#ifndef __KEYWINDOW_H__
#define __KEYWINDOW_H__

/*
 * keyDef
 *  A key cap on the controls help screen.
 *  key            idWinVar (string): key name as used by "bind", e.g. "w" or "space"
 *  pressedImage   material drawn while the key is down
 *  highlightImage material drawn while the cursor is over the bind or title window
 *  Defaults (SetDefaults): background guis/assets/help/key.tga, both images
 *  guis/assets/help/keyhighlighted.tga, matColor 0.8 0.8 0.8 1, text centred, shadowed, scale 0.2
 */
class hhKeyWindow : public idWindow {
public:
	hhKeyWindow( idUserInterfaceLocal* gui );

	virtual void		PostParse();
	virtual void		DrawBackground( const idRectangle& drawRect );
	virtual void		DrawBorderAndCaption( const idRectangle& drawRect );
	virtual idWinVar*	GetWinVarByName( const char* _name, bool winLookup = false, drawWin_t** owner = NULL );

	virtual void		SetDefaults();
	void				SetBinding( const char* binding );
	void				SetMatColor( const idVec4& color );
	void				SetBindWindow( idWindow* win )
	{
		bindWindow = win;
	}
	void				SetTitleWindow( idWindow* win )
	{
		titleWindow = win;
	}

private:
	virtual bool		ParseInternalVar( const char* name, idParser* src );
	virtual bool		ParseInternalVar( const char* name, idTokenParser* src );
	void				CommonInit();
	bool				IsKeyDown();

	const idMaterial*	pressedMat;			// pressedImage
	const idMaterial*	highlightMat;		// highlightImage
	idWinStr			key;				// "key"
	idWindow*			bindWindow;
	idWindow*			titleWindow;
};

#endif // __KEYWINDOW_H__
