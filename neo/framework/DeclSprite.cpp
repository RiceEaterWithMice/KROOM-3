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

In addition, the Doom 3 BFG Edition Source Code is also subject to certain additional terms. You should have received a copy of these additional terms immediately following the terms and conditions of the GNU General Public License which accompanied the Doom 3 BFG Edition Source Code. If not, please request a copy in writing from id Software at the address below.

If you have questions concerning the license or the applicable terms, you may contact in writing id Software LLC, c/o ZeniMax Media Inc., Suite 120, Rockville, Maryland 20850 USA.

===========================================================================
*/

#include "precompiled.h"
#pragma hdrstop

/*
=================
idDeclSprite::idDeclSprite
=================
*/
idDeclSprite::idDeclSprite()
{
	material = NULL;
	frameCount = 0;
	frameRate = 0.0f;
	playbackMode = SPRITE_PLAYBACK_LOOP;
	facingMode = SPRITE_DECL_FACING_CAMERA;
	hasPivotOverride = false;
	pivot.Set( 0.5f, 0.5f );
}

/*
=================
idDeclSprite::Size
=================
*/
size_t idDeclSprite::Size() const
{
	return sizeof( *this );
}

/*
=================
idDeclSprite::FreeData
=================
*/
void idDeclSprite::FreeData()
{
	anchors.Clear();
	damageZones.Clear();
	material = NULL;
	materialName.Clear();
	frameCount = 0;
	frameRate = 0.0f;
	playbackMode = SPRITE_PLAYBACK_LOOP;
	facingMode = SPRITE_DECL_FACING_CAMERA;
	hasPivotOverride = false;
	pivot.Set( 0.5f, 0.5f );
}

/*
=================
idDeclSprite::DefaultDefinition
=================
*/
const char* idDeclSprite::DefaultDefinition() const
{
	return
		"{\n"
		"\tmaterial _default\n"
		"\tframeCount 1\n"
		"\tframeRate 0\n"
		"\tplayback loop\n"
		"\tfacing camera\n"
		"}";
}

/*
=================
idDeclSprite::GetAtlasColumns
=================
*/
int idDeclSprite::GetAtlasColumns() const
{
	return material ? material->GetSpriteAtlasColumns() : 1;
}

/*
=================
idDeclSprite::GetAtlasRows
=================
*/
int idDeclSprite::GetAtlasRows() const
{
	return material ? material->GetSpriteAtlasRows() : 1;
}

/*
=================
idDeclSprite::GetFrameCount
=================
*/
int idDeclSprite::GetFrameCount() const
{
	if( frameCount > 0 )
	{
		return frameCount;
	}

	if( facingMode == SPRITE_DECL_FACING_DIRECTIONAL )
	{
		// Directional atlas rows are reserved for viewing directions.
		return GetAtlasColumns();
	}

	return GetAtlasColumns() * GetAtlasRows();
}

/*
=================
idDeclSprite::GetPivot
=================
*/
const idVec2& idDeclSprite::GetPivot() const
{
	if( hasPivotOverride || material == NULL )
	{
		return pivot;
	}

	return material->GetSpritePivot();
}

/*
=================
idDeclSprite::GetAnchorPosition
=================
*/
bool idDeclSprite::GetAnchorPosition( const char* name, int frame, idVec2& position ) const
{
	if( !name || !name[0] )
	{
		return false;
	}

	const spriteDeclAnchor_t* fallback = NULL;
	for( int i = 0; i < anchors.Num(); i++ )
	{
		const spriteDeclAnchor_t& anchor = anchors[i];
		if( anchor.name.Icmp( name ) != 0 )
		{
			continue;
		}

		if( anchor.frame == frame )
		{
			position = anchor.position;
			return true;
		}
		if( anchor.frame == -1 )
		{
			fallback = &anchor;
		}
	}

	if( fallback )
	{
		position = fallback->position;
		return true;
	}

	return false;
}

/*
=================
idDeclSprite::HasAnchor
=================
*/
bool idDeclSprite::HasAnchor( const char* name ) const
{
	if( !name || !name[0] )
	{
		return false;
	}

	for( int i = 0; i < anchors.Num(); i++ )
	{
		if( !anchors[i].name.Icmp( name ) )
		{
			return true;
		}
	}
	return false;
}

/*
=================
idDeclSprite::GetDamageZoneName
=================
*/
const char* idDeclSprite::GetDamageZoneName( int index ) const
{
	if( index < 0 || index >= damageZones.Num() )
	{
		return "";
	}
	return damageZones[index].name.c_str();
}

/*
=================
idDeclSprite::GetDamageZoneAtPoint
=================
*/
bool idDeclSprite::GetDamageZoneAtPoint( int frame, float x, float y, idStr& name ) const
{
	// Frame-specific regions are more specific than declaration-wide regions.
	for( int pass = 0; pass < 2; pass++ )
	{
		const int requestedFrame = ( pass == 0 ) ? frame : -1;
		for( int i = 0; i < damageZones.Num(); i++ )
		{
			const spriteDeclDamageZone_t& zone = damageZones[i];
			if( zone.frame != requestedFrame )
			{
				continue;
			}
			if( x >= zone.bounds.x && x <= zone.bounds.z &&
				y >= zone.bounds.y && y <= zone.bounds.w )
			{
				name = zone.name;
				return true;
			}
		}
	}
	return false;
}

/*
=================
idDeclSprite::Parse
=================
*/
bool idDeclSprite::Parse( const char* text, const int textLength, bool allowBinaryVersion )
{
	(void)allowBinaryVersion;

	idLexer src;
	idToken token;
	bool foundClosingBrace = false;

	src.LoadMemory( text, textLength, GetFileName(), GetLineNum() );
	src.SetFlags( DECL_LEXER_FLAGS );
	src.SkipUntilString( "{" );

	while( src.ReadToken( &token ) )
	{
		if( !token.Icmp( "}" ) )
		{
			foundClosingBrace = true;
			break;
		}

		if( !token.Icmp( "material" ) )
		{
			if( !src.ReadToken( &token ) )
			{
				src.Warning( "expected a material name" );
				MakeDefault();
				return false;
			}
			materialName = token.c_str();
			material = declManager->FindMaterial( materialName.c_str() );
			continue;
		}

		if( !token.Icmp( "anchor" ) || !token.Icmp( "frameAnchor" ) )
		{
			const bool frameSpecific = !token.Icmp( "frameAnchor" );
			spriteDeclAnchor_t anchor;
			anchor.frame = frameSpecific ? src.ParseInt() : -1;

			if( !src.ReadToken( &token ) )
			{
				src.Warning( "expected a sprite anchor name" );
				MakeDefault();
				return false;
			}
			anchor.name = token.c_str();
			anchor.position.x = src.ParseFloat();
			anchor.position.y = src.ParseFloat();

			bool replaced = false;
			for( int i = 0; i < anchors.Num(); i++ )
			{
				if( anchors[i].name.Icmp( anchor.name ) == 0 && anchors[i].frame == anchor.frame )
				{
					anchors[i] = anchor;
					replaced = true;
					break;
				}
			}
			if( !replaced )
			{
				anchors.Append( anchor );
			}
			continue;
		}

		if( !token.Icmp( "damageZone" ) || !token.Icmp( "frameDamageZone" ) )
		{
			const bool frameSpecific = !token.Icmp( "frameDamageZone" );
			spriteDeclDamageZone_t zone;
			zone.frame = frameSpecific ? src.ParseInt() : -1;

			if( !src.ReadToken( &token ) )
			{
				src.Warning( "expected a sprite damage-zone name" );
				MakeDefault();
				return false;
			}
			zone.name = token.c_str();

			const float x = src.ParseFloat();
			const float y = src.ParseFloat();
			const float width = src.ParseFloat();
			const float height = src.ParseFloat();
			zone.bounds.Set( x, y, x + width, y + height );

			bool replaced = false;
			for( int i = 0; i < damageZones.Num(); i++ )
			{
				if( damageZones[i].name.Icmp( zone.name ) == 0 && damageZones[i].frame == zone.frame )
				{
					damageZones[i] = zone;
					replaced = true;
					break;
				}
			}
			if( !replaced )
			{
				damageZones.Append( zone );
			}
			continue;
		}

		if( !token.Icmp( "frameCount" ) )
		{
			frameCount = src.ParseInt();
			continue;
		}

		if( !token.Icmp( "frameRate" ) )
		{
			frameRate = src.ParseFloat();
			continue;
		}

		if( !token.Icmp( "playback" ) )
		{
			if( !src.ReadToken( &token ) )
			{
				src.Warning( "expected a sprite playback mode" );
				MakeDefault();
				return false;
			}

			if( !token.Icmp( "loop" ) )
			{
				playbackMode = SPRITE_PLAYBACK_LOOP;
			}
			else if( !token.Icmp( "once" ) )
			{
				playbackMode = SPRITE_PLAYBACK_ONCE;
			}
			else if( !token.Icmp( "pingpong" ) )
			{
				playbackMode = SPRITE_PLAYBACK_PINGPONG;
			}
			else
			{
				src.Warning( "unknown sprite playback mode '%s'", token.c_str() );
				MakeDefault();
				return false;
			}
			continue;
		}

		if( !token.Icmp( "facing" ) )
		{
			if( !src.ReadToken( &token ) )
			{
				src.Warning( "expected a sprite facing mode" );
				MakeDefault();
				return false;
			}

			if( !token.Icmp( "camera" ) )
			{
				facingMode = SPRITE_DECL_FACING_CAMERA;
			}
			else if( !token.Icmp( "upright" ) )
			{
				facingMode = SPRITE_DECL_FACING_UPRIGHT;
			}
			else if( !token.Icmp( "directional" ) )
			{
				facingMode = SPRITE_DECL_FACING_DIRECTIONAL;
			}
			else
			{
				src.Warning( "unknown sprite facing mode '%s'", token.c_str() );
				MakeDefault();
				return false;
			}
			continue;
		}

		if( !token.Icmp( "pivot" ) )
		{
			if( !src.ReadToken( &token ) )
			{
				src.Warning( "expected a sprite pivot" );
				MakeDefault();
				return false;
			}

			if( !token.Icmp( "material" ) )
			{
				hasPivotOverride = false;
			}
			else if( !token.Icmp( "center" ) )
			{
				pivot.Set( 0.5f, 0.5f );
				hasPivotOverride = true;
			}
			else if( !token.Icmp( "bottomCenter" ) )
			{
				pivot.Set( 0.5f, 0.0f );
				hasPivotOverride = true;
			}
			else if( !token.Icmp( "topCenter" ) )
			{
				pivot.Set( 0.5f, 1.0f );
				hasPivotOverride = true;
			}
			else if( !token.Icmp( "bottomLeft" ) )
			{
				pivot.Set( 0.0f, 0.0f );
				hasPivotOverride = true;
			}
			else if( !token.Icmp( "bottomRight" ) )
			{
				pivot.Set( 1.0f, 0.0f );
				hasPivotOverride = true;
			}
			else if( !token.Icmp( "topLeft" ) )
			{
				pivot.Set( 0.0f, 1.0f );
				hasPivotOverride = true;
			}
			else if( !token.Icmp( "topRight" ) )
			{
				pivot.Set( 1.0f, 1.0f );
				hasPivotOverride = true;
			}
			else
			{
				src.UnreadToken( &token );
				pivot.x = src.ParseFloat();
				pivot.y = src.ParseFloat();
				hasPivotOverride = true;
			}
			continue;
		}

		src.Warning( "unknown sprite declaration token '%s'", token.c_str() );
		MakeDefault();
		return false;
	}

	if( src.HadError() || !foundClosingBrace )
	{
		src.Warning( "incomplete sprite declaration '%s'", GetName() );
		MakeDefault();
		return false;
	}

	if( material == NULL || materialName.Length() == 0 )
	{
		src.Warning( "sprite declaration '%s' requires a material", GetName() );
		MakeDefault();
		return false;
	}

	if( frameCount < 0 )
	{
		src.Warning( "sprite declaration '%s' has an invalid frameCount", GetName() );
		MakeDefault();
		return false;
	}

	if( !( frameRate >= 0.0f && frameRate <= 10000.0f ) )
	{
		src.Warning( "sprite declaration '%s' has an invalid frameRate", GetName() );
		MakeDefault();
		return false;
	}

	if( hasPivotOverride &&
		!( pivot.x >= 0.0f && pivot.x <= 1.0f && pivot.y >= 0.0f && pivot.y <= 1.0f ) )
	{
		src.Warning( "sprite declaration '%s' has a pivot outside the normalized 0..1 range", GetName() );
		MakeDefault();
		return false;
	}

	const int atlasColumns = GetAtlasColumns();
	const int atlasRows = GetAtlasRows();
	const int availableFrames = ( facingMode == SPRITE_DECL_FACING_DIRECTIONAL ) ?
		atlasColumns : atlasColumns * atlasRows;

	if( atlasColumns < 1 || atlasColumns > 256 || atlasRows < 1 || atlasRows > 256 ||
		availableFrames < 1 || ( frameCount > 0 && frameCount > availableFrames ) )
	{
		src.Warning( "sprite declaration '%s' does not fit its material atlas", GetName() );
		MakeDefault();
		return false;
	}

	for( int i = 0; i < anchors.Num(); i++ )
	{
		const spriteDeclAnchor_t& anchor = anchors[i];
		if( ( anchor.frame < -1 || anchor.frame >= GetFrameCount() ) ||
			anchor.position.x < 0.0f || anchor.position.x > 1.0f ||
			anchor.position.y < 0.0f || anchor.position.y > 1.0f )
		{
			src.Warning( "sprite declaration '%s' has an invalid anchor '%s'", GetName(), anchor.name.c_str() );
			MakeDefault();
			return false;
		}
	}

	for( int i = 0; i < damageZones.Num(); i++ )
	{
		const spriteDeclDamageZone_t& zone = damageZones[i];
		if( zone.frame < -1 || zone.frame >= GetFrameCount() ||
			zone.bounds.x < 0.0f || zone.bounds.y < 0.0f ||
			zone.bounds.z > 1.0f || zone.bounds.w > 1.0f ||
			zone.bounds.x >= zone.bounds.z || zone.bounds.y >= zone.bounds.w )
		{
			src.Warning( "sprite declaration '%s' has an invalid damage zone '%s'", GetName(), zone.name.c_str() );
			MakeDefault();
			return false;
		}
	}

	return true;
}
