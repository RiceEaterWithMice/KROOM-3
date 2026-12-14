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
 * Prey (2006) retail GUI window reconstruction.
 * Names, base classes and variable names come from the symbol table and strings of the retail
 * Mac PREY binary (no disassembly). Behaviour is inferred, not copied: no retail .gui files were
 * available to verify it. Parts marked GUESS need checking against a retail .gui.
 */

#ifndef __KEYWINDOW_H__
#define __KEYWINDOW_H__

/*
 * keyDef (retail: hhKeyWindow : idWindow)
 *  A key cap on the controls help / keybinding screen.
 *  keyCode        key name as used by "bind" (e.g. "w", "space")
 *  pressedImage   material drawn while the mouse button is held on the key
 *  highlightImage material drawn while the key is hovered or has a binding set
 *  matColor / hoverMatColor are the inherited window vars.
 *  The binding text is published in the gui state as "Binding_<keyCode>" (string present in retail).
 */
class hhKeyWindow : public idWindow {
public:
	hhKeyWindow( idUserInterfaceLocal* gui );

	virtual const char*	HandleEvent( const sysEvent_t* event, bool* updateVisuals );
	virtual void		PostParse();
	virtual void		Draw( int time, float x, float y );
	virtual void		DrawBackground( const idRectangle& drawRect );
	virtual idWinVar*	GetWinVarByName( const char* _name, bool winLookup = false, drawWin_t** owner = NULL );

	void				SetBinding( const char* binding );
	void				SetMatColor( const idVec4& color );
	void				SetBindWindow( idWindow* win ) { bindWindow = win; }
	void				SetTitleWindow( idWindow* win ) { titleWindow = win; }

private:
	virtual bool		ParseInternalVar( const char* name, idParser* src );
	void				CommonInit();

	idStr				keyName;			// keyCode
	idStr				binding;
	idWinBackground		pressedName;		// pressedImage
	idWinBackground		highlightName;		// highlightImage
	const idMaterial*	pressedMat;
	const idMaterial*	highlightMat;
	idWindow*			bindWindow;			// GUESS: window told about the selected key
	idWindow*			titleWindow;		// GUESS: window that shows the binding text
	bool				pressed;
};

#endif // __KEYWINDOW_H__
