/*
===========================================================================

Prey (2006) GUI render demo state, see DemoState.h.

===========================================================================
*/

#include "precompiled.h"
#pragma hdrstop

#include "DeviceContext.h"
#include "Window.h"
#include "UserInterfaceLocal.h"
#include "SimpleWindow.h"
#include "DemoState.h"

static const float HHDEMO_DEFAULT_RECT_W = 640.0f;
static const float HHDEMO_DEFAULT_RECT_H = 480.0f;
static const float HHDEMO_DEFAULT_TEXTSCALE = 0.35f;

/*
================
hhDemoState::hhDemoState

The zero state, retail allocates it this way for a window that has never been recorded.
================
*/
hhDemoState::hhDemoState()
{
	visible = false;
	rect.x = rect.y = rect.w = rect.h = 0.0f;
	backColor.Zero();
	matColor.Zero();
	foreColor.Zero();
	borderColor.Zero();
	textScale = 0.0f;
	flags = 0;
	matScalex = matScaley = 0.0f;
	borderSize = 0.0f;
	textAlignx = textAligny = 0.0f;
	rotate = 0.0f;
	shear.Zero();
	textShadow = 0;
	font = NULL;
	cursor = 0;
	textAlign = 0;
}

/*
================
hhDemoState::InitDefaults

The values a field has when its bit is not set in the bitmask.
================
*/
void hhDemoState::InitDefaults()
{
	visible = true;
	rect.x = rect.y = 0.0f;
	rect.w = HHDEMO_DEFAULT_RECT_W;
	rect.h = HHDEMO_DEFAULT_RECT_H;
	backColor.Zero();
	matColor.Set( 1.0f, 1.0f, 1.0f, 1.0f );
	foreColor.Set( 1.0f, 1.0f, 1.0f, 1.0f );
	borderColor.Zero();
	textScale = HHDEMO_DEFAULT_TEXTSCALE;
	text.Clear();
	backgroundName.Clear();
	flags = 0;
	matScalex = matScaley = 1.0f;
	borderSize = 0.0f;
	textAlignx = textAligny = 0.0f;
	rotate = 0.0f;
	shear.Zero();
	textShadow = 0;
	font = renderSystem->RegisterFont( "" );
	cursor = 0;
	textAlign = 0;
}

/*
================
hhDemoState::InitFromWin
================
*/
void hhDemoState::InitFromWin( idWindow *win )
{
	visible = win->visible;
	backgroundName = win->backGroundName.c_str();
	text = win->text.c_str();
	rect = win->rect;
	cursor = win->cursor;
	flags = win->flags;
	matScalex = win->matScalex;
	matScaley = win->matScaley;
	borderSize = win->borderSize;
	borderColor = win->borderColor;
	backColor = win->backColor;
	matColor = win->matColor;
	foreColor = win->foreColor;
	rotate = win->rotate;
	shear = win->shear;
	font = win->font;
	textAlign = win->textAlign;
	textAlignx = win->textAlignx;
	textAligny = win->textAligny;
	textShadow = win->textShadow;
	textScale = win->textScale;
}

/*
================
hhDemoState::InitFromSimple
================
*/
void hhDemoState::InitFromSimple( idSimpleWindow *simp )
{
	visible = simp->visible;
	backgroundName = simp->backGroundName.c_str();
	text = simp->text.c_str();
	rect = simp->rect;
	cursor = 0;
	flags = simp->flags;
	matScalex = simp->matScalex;
	matScaley = simp->matScaley;
	borderSize = simp->borderSize;
	borderColor = simp->borderColor;
	backColor = simp->backColor;
	matColor = simp->matColor;
	foreColor = simp->foreColor;
	rotate = simp->rotate;
	shear = simp->shear;
	font = simp->font;
	textAlign = simp->textAlign;
	textAlignx = simp->textAlignx;
	textAligny = simp->textAligny;
	textShadow = simp->textShadow;
	textScale = simp->textScale;
}

/*
================
hhDemoState::operator==
================
*/
bool hhDemoState::operator==( const hhDemoState &o ) const
{
	return visible == o.visible
		&& rect.x == o.rect.x && rect.y == o.rect.y && rect.w == o.rect.w && rect.h == o.rect.h
		&& backColor == o.backColor
		&& matColor == o.matColor
		&& foreColor == o.foreColor
		&& borderColor == o.borderColor
		&& textScale == o.textScale
		&& text.Cmp( o.text.c_str() ) == 0
		&& backgroundName.Cmp( o.backgroundName.c_str() ) == 0
		&& flags == o.flags
		&& matScalex == o.matScalex
		&& matScaley == o.matScaley
		&& borderSize == o.borderSize
		&& textAlignx == o.textAlignx
		&& textAligny == o.textAligny
		&& rotate == o.rotate
		&& shear == o.shear
		&& textShadow == o.textShadow
		&& font == o.font
		&& cursor == o.cursor
		&& textAlign == o.textAlign;
}

/*
================
hhDemoState::BuildMask

A window that is not visible writes nothing but its children count.
================
*/
int hhDemoState::BuildMask() const
{
	int mask = 0;

	if( visible )								mask |= HHDEMO_VISIBLE;
	if( backgroundName.Length() )				mask |= HHDEMO_BACKGROUND;
	if( text.Length() )						mask |= HHDEMO_TEXT;
	if( rect.x != 0.0f || rect.y != 0.0f || rect.w != HHDEMO_DEFAULT_RECT_W || rect.h != HHDEMO_DEFAULT_RECT_H )
	{
		mask |= HHDEMO_RECT;
	}
	if( cursor )								mask |= HHDEMO_CURSOR;
	if( flags )								mask |= HHDEMO_FLAGS;
	if( matScalex != 1.0f || matScaley != 1.0f ) mask |= HHDEMO_MATSCALE;
	if( borderSize != 0.0f || borderColor != vec4_zero ) mask |= HHDEMO_BORDER;
	if( backColor != vec4_zero )				mask |= HHDEMO_BACKCOLOR;
	if( matColor != idVec4( 1.0f, 1.0f, 1.0f, 1.0f ) )	mask |= HHDEMO_MATCOLOR;
	if( foreColor != idVec4( 1.0f, 1.0f, 1.0f, 1.0f ) ) mask |= HHDEMO_FORECOLOR;
	if( rotate != 0.0f )						mask |= HHDEMO_ROTATE;
	if( shear.x != 0.0f || shear.y != 0.0f )	mask |= HHDEMO_SHEAR;
	if( font != renderSystem->RegisterFont( "" ) )	mask |= HHDEMO_FONTNUM;
	if( textAlign )							mask |= HHDEMO_TEXTALIGN;
	if( textAlignx != 0.0f )					mask |= HHDEMO_TEXTALIGNX;
	if( textAligny != 0.0f )					mask |= HHDEMO_TEXTALIGNY;
	if( textShadow )							mask |= HHDEMO_TEXTSHADOW;
	if( textScale != HHDEMO_DEFAULT_TEXTSCALE ) mask |= HHDEMO_TEXTSCALE;

	if( !( mask & HHDEMO_VISIBLE ) )
	{
		mask = 0;
	}
	return mask;
}

/*
================
hhDemoState::WriteFields
================
*/
void hhDemoState::WriteFields( idDemoFile *f, int mask ) const
{
	if( mask & HHDEMO_BACKGROUND )
	{
		f->SetLog( true, "background" );
		f->WriteHashString( backgroundName.c_str() );
	}
	if( mask & HHDEMO_TEXT )
	{
		f->SetLog( true, "text" );
		f->WriteHashString( text.c_str() );
	}
	if( mask & HHDEMO_RECT )
	{
		f->SetLog( true, "rect" );
		f->WriteFloat( rect.x );
		f->WriteFloat( rect.y );
		f->WriteFloat( rect.w );
		f->WriteFloat( rect.h );
	}
	if( mask & HHDEMO_CURSOR )
	{
		f->SetLog( true, "cursor" );
		f->WriteUnsignedChar( cursor );
	}
	if( mask & HHDEMO_FLAGS )
	{
		f->SetLog( true, "flags" );
		f->WriteUnsignedInt( flags );
	}
	if( mask & HHDEMO_MATSCALE )
	{
		f->SetLog( true, "matscale" );
		f->WriteFloat( matScalex );
		f->WriteFloat( matScaley );
	}
	if( mask & HHDEMO_BORDER )
	{
		f->SetLog( true, "borderstuff" );
		f->WriteFloat( borderSize );
		f->WriteVec4( borderColor );
	}
	if( mask & HHDEMO_BACKCOLOR )
	{
		f->SetLog( true, "backcolor" );
		f->WriteVec4( backColor );
	}
	if( mask & HHDEMO_MATCOLOR )
	{
		f->SetLog( true, "matcolor" );
		f->WriteVec4( matColor );
	}
	if( mask & HHDEMO_FORECOLOR )
	{
		f->SetLog( true, "forecolor" );
		f->WriteVec4( foreColor );
	}
	if( mask & HHDEMO_ROTATE )
	{
		f->SetLog( true, "rotate" );
		f->WriteFloat( rotate );
	}
	if( mask & HHDEMO_SHEAR )
	{
		f->SetLog( true, "shear" );
		f->WriteVec2( shear );
	}
	if( mask & HHDEMO_FONTNUM )
	{
		f->SetLog( true, "fontnum" );
		f->WriteHashString( font ? font->GetName() : "" );
	}
	if( mask & HHDEMO_TEXTALIGN )
	{
		f->SetLog( true, "textalign" );
		f->Write( &textAlign, 1 );
	}
	if( mask & HHDEMO_TEXTALIGNX )
	{
		f->SetLog( true, "textalignx" );
		f->WriteFloat( textAlignx );
	}
	if( mask & HHDEMO_TEXTALIGNY )
	{
		f->SetLog( true, "textaligny" );
		f->WriteFloat( textAligny );
	}
	if( mask & HHDEMO_TEXTSHADOW )
	{
		f->SetLog( true, "textshadow" );
		f->Write( &textShadow, 1 );
	}
	if( mask & HHDEMO_TEXTSCALE )
	{
		f->SetLog( true, "textscale" );
		f->WriteFloat( textScale );
	}
}

/*
================
hhDemoState::ReadFields
================
*/
void hhDemoState::ReadFields( idDemoFile *f, int mask )
{
	InitDefaults();
	visible = ( mask & HHDEMO_VISIBLE ) != 0;

	if( mask & HHDEMO_BACKGROUND )
	{
		f->SetLog( true, "background" );
		backgroundName = f->ReadHashString();
	}
	if( mask & HHDEMO_TEXT )
	{
		f->SetLog( true, "text" );
		text = f->ReadHashString();
	}
	if( mask & HHDEMO_RECT )
	{
		f->SetLog( true, "rect" );
		f->ReadFloat( rect.x );
		f->ReadFloat( rect.y );
		f->ReadFloat( rect.w );
		f->ReadFloat( rect.h );
	}
	if( mask & HHDEMO_CURSOR )
	{
		f->SetLog( true, "cursor" );
		f->ReadUnsignedChar( cursor );
	}
	if( mask & HHDEMO_FLAGS )
	{
		f->SetLog( true, "flags" );
		f->ReadUnsignedInt( flags );
	}
	if( mask & HHDEMO_MATSCALE )
	{
		f->SetLog( true, "matscale" );
		f->ReadFloat( matScalex );
		f->ReadFloat( matScaley );
	}
	if( mask & HHDEMO_BORDER )
	{
		f->SetLog( true, "borderstuff" );
		f->ReadFloat( borderSize );
		f->ReadVec4( borderColor );
	}
	if( mask & HHDEMO_BACKCOLOR )
	{
		f->SetLog( true, "backcolor" );
		f->ReadVec4( backColor );
	}
	if( mask & HHDEMO_MATCOLOR )
	{
		f->SetLog( true, "matcolor" );
		f->ReadVec4( matColor );
	}
	if( mask & HHDEMO_FORECOLOR )
	{
		f->SetLog( true, "forecolor" );
		f->ReadVec4( foreColor );
	}
	if( mask & HHDEMO_ROTATE )
	{
		f->SetLog( true, "rotate" );
		f->ReadFloat( rotate );
	}
	if( mask & HHDEMO_SHEAR )
	{
		f->SetLog( true, "shear" );
		f->ReadVec2( shear );
	}
	if( mask & HHDEMO_FONTNUM )
	{
		f->SetLog( true, "fontnum" );
		font = renderSystem->RegisterFont( f->ReadHashString() );
	}
	if( mask & HHDEMO_TEXTALIGN )
	{
		f->SetLog( true, "textalign" );
		f->Read( &textAlign, 1 );
	}
	if( mask & HHDEMO_TEXTALIGNX )
	{
		f->SetLog( true, "textalignx" );
		f->ReadFloat( textAlignx );
	}
	if( mask & HHDEMO_TEXTALIGNY )
	{
		f->SetLog( true, "textaligny" );
		f->ReadFloat( textAligny );
	}
	if( mask & HHDEMO_TEXTSHADOW )
	{
		f->SetLog( true, "textshadow" );
		f->Read( &textShadow, 1 );
	}
	if( mask & HHDEMO_TEXTSCALE )
	{
		f->SetLog( true, "textscale" );
		f->ReadFloat( textScale );
	}
}

/*
================
hhDemoState::ApplyToWin

The winvar assignments also write the gui dictionary, as the retail reader does.
================
*/
void hhDemoState::ApplyToWin( idWindow *win ) const
{
	win->visible = visible;
	win->rect = idVec4( rect.x, rect.y, rect.w, rect.h );
	win->backColor = backColor;
	win->matColor = matColor;
	win->foreColor = foreColor;
	win->borderColor = borderColor;
	win->textScale = textScale;
	win->rotate = rotate;
	win->shear = shear;
	win->text = text;
	win->backGroundName = backgroundName;
	if( backgroundName.Length() )
	{
		win->background = declManager->FindMaterial( backgroundName.c_str() );
	}
	else
	{
		win->background = NULL;
	}
	win->flags = flags;
	win->matScalex = matScalex;
	win->matScaley = matScaley;
	win->borderSize = borderSize;
	win->textAlignx = textAlignx;
	win->textAligny = textAligny;
	win->textShadow = textShadow;
	win->font = font;
	win->cursor = cursor;
	win->textAlign = textAlign;
}

/*
================
hhDemoState::ApplyToSimple
================
*/
void hhDemoState::ApplyToSimple( idSimpleWindow *simp ) const
{
	simp->visible = visible;
	simp->rect = idVec4( rect.x, rect.y, rect.w, rect.h );
	simp->backColor = backColor;
	simp->matColor = matColor;
	simp->foreColor = foreColor;
	simp->borderColor = borderColor;
	simp->textScale = textScale;
	simp->rotate = rotate;
	simp->shear = shear;
	simp->text = text;
	simp->backGroundName = backgroundName;
	if( backgroundName.Length() )
	{
		simp->background = declManager->FindMaterial( backgroundName.c_str() );
		simp->background->SetSort( SS_GUI );
	}
	else
	{
		simp->background = NULL;
	}
	simp->flags = flags;
	simp->matScalex = matScalex;
	simp->matScaley = matScaley;
	simp->borderSize = borderSize;
	simp->textAlignx = textAlignx;
	simp->textAligny = textAligny;
	simp->textShadow = textShadow;
	simp->font = font;
	simp->textAlign = textAlign;
}
