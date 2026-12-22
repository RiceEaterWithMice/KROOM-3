/*
===========================================================================

Doom 3 BFG Edition GPL Source Code
Copyright (C) 1993-2012 id Software LLC, a ZeniMax Media company.
Copyright (C) 2026 Justin Marshall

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

If you have questions concerning the license or the applicable additional terms, you may contact in writing id Software LLC, c/o ZeniMax Media Inc., Suite 120, Rockville, Maryland 20850 USA.

===========================================================================
*/

#ifndef __DECLSPRITE_H__
#define __DECLSPRITE_H__

/*
===============================================================================

	idDeclSprite

	Sprite declarations describe animation and billboard behavior while the
	associated material owns its image and atlas layout.

	Example:

	{
		material		textures/sprites/creature
		frameCount	8
		frameRate	12
		playback		loop
		facing			directional
		pivot			bottomCenter
	}

	Atlas columns and rows come from the material's spriteAtlasGrid metadata.
	The pivot defaults to the material pivot and may be overridden here.

===============================================================================
*/

class idMaterial;

typedef struct spriteDeclAnchor_s
{
	idStr	name;
	int		frame;		// -1 supplies the default position for every frame.
	idVec2	position;	// Normalized image coordinates: origin is top-left.
} spriteDeclAnchor_t;

typedef struct spriteDeclDamageZone_s
{
	idStr	name;
	int		frame;		// -1 supplies the default region for every frame.
	idVec4	bounds;		// Normalized left, top, right, bottom coordinates.
} spriteDeclDamageZone_t;

typedef enum
{
	SPRITE_PLAYBACK_LOOP,
	SPRITE_PLAYBACK_ONCE,
	SPRITE_PLAYBACK_PINGPONG
} spritePlaybackMode_t;

typedef enum
{
	SPRITE_DECL_FACING_CAMERA = 0,
	SPRITE_DECL_FACING_UPRIGHT,
	SPRITE_DECL_FACING_DIRECTIONAL
} spriteDeclFacingMode_t;

class idDeclSprite : public idDecl
{
public:
	idDeclSprite();
	virtual					~idDeclSprite() {}

	virtual size_t			Size() const;
	virtual const char*		DefaultDefinition() const;
	virtual bool			Parse( const char* text, const int textLength, bool allowBinaryVersion );
	virtual void			FreeData();

	const idMaterial*		GetMaterial() const
	{
		return material;
	}

	const char*			GetMaterialName() const
	{
		return materialName.c_str();
	}

	int						GetAtlasColumns() const;
	int						GetAtlasRows() const;
	int						GetFrameCount() const;
	int						GetDeclaredFrameCount() const
	{
		return frameCount;
	}
	float					GetFrameRate() const
	{
		return frameRate;
	}

	spritePlaybackMode_t	GetPlaybackMode() const
	{
		return playbackMode;
	}

	spriteDeclFacingMode_t	GetFacingMode() const
	{
		return facingMode;
	}

	const idVec2&			GetPivot() const;

	bool					GetAnchorPosition( const char* name, int frame, idVec2& position ) const;
	bool					HasAnchor( const char* name ) const;
	int						GetDamageZoneCount() const { return damageZones.Num(); }
	const char*				GetDamageZoneName( int index ) const;
	bool					GetDamageZoneAtPoint( int frame, float x, float y, idStr& name ) const;

	bool					HasPivotOverride() const
	{
		return hasPivotOverride;
	}

private:
	const idMaterial*		material;
	idStr					materialName;

	// Zero means infer the number of frames from the material atlas.
	int						frameCount;
	float					frameRate;
	spritePlaybackMode_t	playbackMode;
	spriteDeclFacingMode_t	facingMode;

	bool					hasPivotOverride;
	idVec2					pivot;
	idList<spriteDeclAnchor_t> anchors;
	idList<spriteDeclDamageZone_t> damageZones;
};

#endif /* !__DECLSPRITE_H__ */
