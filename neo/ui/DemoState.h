/*
===========================================================================

Prey (2006) GUI render demo state.

HUMANHEAD: reconstructed from the retail Prey executable (hhDemoState,
idWindow/idSimpleWindow::WriteToDemoFile/ReadFromDemoFile). Doom 3's GUI
demo recording is disabled in the 2004 code; retail Prey replaced it with a
delta compressed per window state, which is what this implements.

BFG adaptation: the window font is an idFont, the retail fontNum byte is written as the font name.

This file is part of the Prey SDK port and is subject to the Prey SDK EULA
and, for the id Software derived parts, the Doom 3 Source Code license (GPLv3
with additional terms).

===========================================================================
*/

#ifndef __DEMOSTATE_H__
#define __DEMOSTATE_H__

class idWindow;
class idSimpleWindow;
class idDemoFile;
class idFont;

// bits of the per window demo bitmask, in the order the fields are written
enum
{
	HHDEMO_VISIBLE		= 0x00000001,
	HHDEMO_BACKGROUND	= 0x00000002,
	HHDEMO_RECT			= 0x00000004,
	HHDEMO_CURSOR		= 0x00000008,
	HHDEMO_FLAGS		= 0x00000010,
	HHDEMO_MATSCALE		= 0x00000020,
	HHDEMO_BORDER		= 0x00000040,
	HHDEMO_BACKCOLOR	= 0x00000080,
	HHDEMO_MATCOLOR		= 0x00000100,
	HHDEMO_FORECOLOR	= 0x00000200,
	HHDEMO_ROTATE		= 0x00000400,
	HHDEMO_SHEAR		= 0x00000800,
	HHDEMO_TEXT			= 0x00001000,
	HHDEMO_FONTNUM		= 0x00002000,
	HHDEMO_TEXTALIGN	= 0x00004000,
	HHDEMO_TEXTALIGNX	= 0x00008000,
	HHDEMO_TEXTALIGNY	= 0x00010000,
	HHDEMO_TEXTSHADOW	= 0x00020000,
	HHDEMO_TEXTSCALE	= 0x00040000,
	HHDEMO_UNCHANGED	= 0x10000000
};

class hhDemoState
{
public:
						hhDemoState();

	void				InitFromWin( idWindow *win );
	void				InitFromSimple( idSimpleWindow *simp );
	void				InitDefaults();

	bool				operator==( const hhDemoState &other ) const;

	// bitmask of the fields that differ from the defaults, 0 when not visible
	int					BuildMask() const;

	// the fields selected by mask, in file order
	void				WriteFields( idDemoFile *f, int mask ) const;
	// defaults, then the fields selected by mask
	void				ReadFields( idDemoFile *f, int mask );

	// apply to a window / simple window (the demo fields only)
	void				ApplyToWin( idWindow *win ) const;
	void				ApplyToSimple( idSimpleWindow *simp ) const;

	bool				visible;
	idRectangle			rect;
	idVec4				backColor;
	idVec4				matColor;
	idVec4				foreColor;
	idVec4				borderColor;
	float				textScale;
	idStr				text;
	idStr				backgroundName;
	unsigned int		flags;
	float				matScalex;
	float				matScaley;
	float				borderSize;
	float				textAlignx;
	float				textAligny;
	float				rotate;
	idVec2				shear;
	idFont *			font;			// BFG: fonts are registered by name, see ReadFields
	unsigned char		textShadow;
	unsigned char		cursor;
	unsigned char		textAlign;
};

#endif /* !__DEMOSTATE_H__ */
