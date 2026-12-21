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

#include "RenderCommon.h"
#include "Model_local.h"
#include "GLMatrix.h"

/*
A simple billboard model. Geometry is generated per view, while atlas layout
and placement metadata are read from the entity's material.
*/

static const char* sprite_SnapshotName = "_sprite_Snapshot_";
static const float SPRITE_FALLBACK_SIZE = 16.0f;
static const float SPRITE_EPSILON = 0.001f;
static const float SPRITE_TWO_PI = 6.28318530717958647692f;

static const idMaterial* R_GetSpriteMaterial( const renderEntity_t* renderEntity )
{
	if( renderEntity != NULL && renderEntity->customShader != NULL )
	{
		return renderEntity->customShader;
	}
	return tr.defaultMaterial;
}

static void R_GetSpriteDimensions( const renderEntity_t* renderEntity, const idMaterial* material, float& width, float& height )
{
	int pixelWidth = ( int )SPRITE_FALLBACK_SIZE;
	int pixelHeight = ( int )SPRITE_FALLBACK_SIZE;

	if( material != NULL )
	{
		int materialPixelWidth = 0;
		int materialPixelHeight = 0;
		if( material->GetSpriteFrameSize( materialPixelWidth, materialPixelHeight ) )
		{
			pixelWidth = materialPixelWidth;
			pixelHeight = materialPixelHeight;
		}
	}

	float unitsPerPixel = material != NULL ? material->GetSpriteUnitsPerPixel() : 1.0f;
	if( unitsPerPixel <= 0.0f )
	{
		unitsPerPixel = 1.0f;
	}

	width = pixelWidth * unitsPerPixel;
	height = pixelHeight * unitsPerPixel;

	if( renderEntity != NULL )
	{
		const float explicitWidth = renderEntity->shaderParms[ SHADERPARM_SPRITE_WIDTH ];
		const float explicitHeight = renderEntity->shaderParms[ SHADERPARM_SPRITE_HEIGHT ];

		if( explicitWidth > 0.0f && explicitHeight > 0.0f )
		{
			width = explicitWidth;
			height = explicitHeight;
		}
		else if( explicitWidth > 0.0f )
		{
			height *= explicitWidth / width;
			width = explicitWidth;
		}
		else if( explicitHeight > 0.0f )
		{
			width *= explicitHeight / height;
			height = explicitHeight;
		}
	}

	width = Max( width, SPRITE_EPSILON );
	height = Max( height, SPRITE_EPSILON );
}

static idVec2 R_GetSpritePivot( const renderEntity_t* renderEntity, const idMaterial* material )
{
	idVec2 pivot( 0.5f, 0.5f );
	if( renderEntity != NULL && renderEntity->spritePivotOverride )
	{
		pivot = renderEntity->spritePivot;
	}
	else if( material != NULL )
	{
		pivot = material->GetSpritePivot();
	}
	pivot.x = Max( 0.0f, Min( 1.0f, pivot.x ) );
	pivot.y = Max( 0.0f, Min( 1.0f, pivot.y ) );
	return pivot;
}

static idVec3 R_GetSpriteWorldUp( const renderEntity_t* renderEntity )
{
	idVec3 worldUp = renderEntity->axis[2];
	if( worldUp.Normalize() <= SPRITE_EPSILON )
	{
		worldUp.Set( 0.0f, 0.0f, 1.0f );
	}
	return worldUp;
}

static idVec3 R_GetSpriteWorldRight( const renderEntity_t* renderEntity, const viewDef_t* viewDef, const idVec3& worldUp )
{
	idVec3 worldRight = viewDef->renderView.viewaxis[1] - worldUp * ( viewDef->renderView.viewaxis[1] * worldUp );
	if( worldRight.Normalize() <= SPRITE_EPSILON )
	{
		worldRight = renderEntity->axis[1] - worldUp * ( renderEntity->axis[1] * worldUp );
	}
	if( worldRight.Normalize() <= SPRITE_EPSILON )
	{
		worldRight = worldUp.Cross( renderEntity->axis[0] );
	}
	if( worldRight.Normalize() <= SPRITE_EPSILON )
	{
		worldRight.Set( 1.0f, 0.0f, 0.0f );
	}
	return worldRight;
}

static int R_GetSpriteDirectionalRow( const renderEntity_t* renderEntity, const viewDef_t* viewDef, const idVec3& worldUp, int rows )
{
	if( rows <= 1 )
	{
		return 0;
	}

	idVec3 toViewer = viewDef->renderView.vieworg - renderEntity->origin;
	toViewer -= worldUp * ( toViewer * worldUp );
	if( toViewer.Normalize() <= SPRITE_EPSILON )
	{
		return 0;
	}

	idVec3 forward = renderEntity->axis[0] - worldUp * ( renderEntity->axis[0] * worldUp );
	if( forward.Normalize() <= SPRITE_EPSILON )
	{
		return 0;
	}

	idVec3 side = renderEntity->axis[1] - worldUp * ( renderEntity->axis[1] * worldUp );
	if( side.Normalize() <= SPRITE_EPSILON )
	{
		side = worldUp.Cross( forward );
	}
	if( side.Normalize() <= SPRITE_EPSILON )
	{
		return 0;
	}

	const float forwardDot = Max( -1.0f, Min( 1.0f, toViewer * forward ) );
	float angle = idMath::ACos( forwardDot );
	if( ( toViewer * side ) < 0.0f )
	{
		angle = SPRITE_TWO_PI - angle;
	}

	const int row = ( int )( angle * rows / SPRITE_TWO_PI + 0.5f ) % rows;
	return row;
}

/*
===============
idRenderModelSprite::IsDynamicModel
===============
*/
dynamicModel_t idRenderModelSprite::IsDynamicModel() const
{
	return DM_CONTINUOUS;
}

/*
===============
idRenderModelSprite::IsLoaded
===============
*/
bool idRenderModelSprite::IsLoaded() const
{
	return true;
}

/*
===============
idRenderModelSprite::InstantiateDynamicModel
===============
*/
idRenderModel* idRenderModelSprite::InstantiateDynamicModel( const struct renderEntity_s* renderEntity, const viewDef_t* viewDef, idRenderModel* cachedModel )
{
	idRenderModelStatic* staticModel;
	srfTriangles_t* tri;
	modelSurface_t surf;

	if( cachedModel && !r_useCachedDynamicModels.GetBool() )
	{
		delete cachedModel;
		cachedModel = NULL;
	}

	if( renderEntity == NULL || viewDef == NULL )
	{
		delete cachedModel;
		return NULL;
	}

	if( cachedModel != NULL )
	{
		assert( dynamic_cast<idRenderModelStatic*>( cachedModel ) != NULL );
		assert( idStr::Icmp( cachedModel->Name(), sprite_SnapshotName ) == 0 );

		staticModel = static_cast<idRenderModelStatic*>( cachedModel );
		surf = *staticModel->Surface( 0 );
		tri = surf.geometry;
	}
	else
	{
		staticModel = new( TAG_MODEL ) idRenderModelStatic;
		staticModel->InitEmpty( sprite_SnapshotName );

		tri = R_AllocStaticTriSurf();
		R_AllocStaticTriSurfVerts( tri, 4 );
		R_AllocStaticTriSurfIndexes( tri, 6 );

		for( int i = 0; i < 4; i++ )
		{
			tri->verts[i].Clear();
			tri->verts[i].SetNormal( 1.0f, 0.0f, 0.0f );
			tri->verts[i].SetTangent( 0.0f, 1.0f, 0.0f );
			tri->verts[i].SetBiTangent( 0.0f, 0.0f, 1.0f );
		}

		tri->indexes[0] = 0;
		tri->indexes[1] = 1;
		tri->indexes[2] = 3;
		tri->indexes[3] = 1;
		tri->indexes[4] = 2;
		tri->indexes[5] = 3;
		tri->numVerts = 4;
		tri->numIndexes = 6;

		surf.geometry = tri;
		surf.id = 0;
		surf.shader = tr.defaultMaterial;
		staticModel->AddSurface( surf );
	}

	const idMaterial* spriteMaterial = R_GetSpriteMaterial( renderEntity );
	float width, height;
	R_GetSpriteDimensions( renderEntity, spriteMaterial, width, height );
	const idVec2 pivot = R_GetSpritePivot( renderEntity, spriteMaterial );

	int columns = spriteMaterial != NULL ? spriteMaterial->GetSpriteAtlasColumns() : 1;
	int rows = spriteMaterial != NULL ? spriteMaterial->GetSpriteAtlasRows() : 1;
	columns = Max( 1, columns );
	rows = Max( 1, rows );

	int facingMode = idMath::Ftoi( renderEntity->shaderParms[ SHADERPARM_SPRITE_FACING ] );
	if( facingMode < SPRITE_FACING_CAMERA || facingMode > SPRITE_FACING_DIRECTIONAL )
	{
		facingMode = SPRITE_FACING_CAMERA;
	}
	const int frame = Max( 0, ( int )renderEntity->shaderParms[ SHADERPARM_SPRITE_FRAME ] );
	int frameColumn;
	int frameRow;

	if( facingMode == SPRITE_FACING_DIRECTIONAL )
	{
		frameColumn = Min( frame, columns - 1 );
		const idVec3 worldUp = R_GetSpriteWorldUp( renderEntity );
		frameRow = R_GetSpriteDirectionalRow( renderEntity, viewDef, worldUp, rows );
	}
	else
	{
		const int frameCount = columns * rows;
		const int clampedFrame = Min( frame, frameCount - 1 );
		frameColumn = clampedFrame % columns;
		frameRow = clampedFrame / columns;
	}

	const float u0 = ( float )frameColumn / columns;
	const float u1 = ( float )( frameColumn + 1 ) / columns;
	const float v0 = ( float )frameRow / rows;
	const float v1 = ( float )( frameRow + 1 ) / rows;

	// Keep the existing vertex/UV winding: vertex zero is the upper-right corner.
	tri->verts[0].SetTexCoord( u0, v0 );
	tri->verts[1].SetTexCoord( u1, v0 );
	tri->verts[2].SetTexCoord( u1, v1 );
	tri->verts[3].SetTexCoord( u0, v1 );

	int red = idMath::Ftoi( renderEntity->shaderParms[ SHADERPARM_RED ] * 255.0f );
	int green = idMath::Ftoi( renderEntity->shaderParms[ SHADERPARM_GREEN ] * 255.0f );
	int blue = idMath::Ftoi( renderEntity->shaderParms[ SHADERPARM_BLUE ] * 255.0f );
	int alpha = idMath::Ftoi( renderEntity->shaderParms[ SHADERPARM_ALPHA ] * 255.0f );

	idVec3 worldRight;
	idVec3 worldUp;
	if( facingMode == SPRITE_FACING_CAMERA )
	{
		worldRight = viewDef->renderView.viewaxis[1];
		worldUp = viewDef->renderView.viewaxis[2];
	}
	else
	{
		worldUp = R_GetSpriteWorldUp( renderEntity );
		worldRight = R_GetSpriteWorldRight( renderEntity, viewDef, worldUp );
	}

	if( viewDef->isMirror )
	{
		worldRight = -worldRight;
	}

	float modelMatrix[16];
	R_AxisToModelMatrix( renderEntity->axis, renderEntity->origin, modelMatrix );

	idVec3 right;
	idVec3 up;
	R_GlobalVectorToLocal( modelMatrix, worldRight, right );
	R_GlobalVectorToLocal( modelMatrix, worldUp, up );

	const idVec3 rightExtent = right * width;
	const idVec3 upExtent = up * height;

	tri->verts[0].xyz = rightExtent * ( 1.0f - pivot.x ) + upExtent * ( 1.0f - pivot.y );
	tri->verts[1].xyz = rightExtent * ( -pivot.x ) + upExtent * ( 1.0f - pivot.y );
	tri->verts[2].xyz = rightExtent * ( -pivot.x ) + upExtent * ( -pivot.y );
	tri->verts[3].xyz = rightExtent * ( 1.0f - pivot.x ) + upExtent * ( -pivot.y );

	for( int i = 0; i < 4; i++ )
	{
		tri->verts[i].color[0] = red;
		tri->verts[i].color[1] = green;
		tri->verts[i].color[2] = blue;
		tri->verts[i].color[3] = alpha;
	}

	R_BoundTriSurf( tri );
	staticModel->bounds = tri->bounds;
	return staticModel;
}

/*
===============
idRenderModelSprite::Bounds
===============
*/
idBounds idRenderModelSprite::Bounds( const struct renderEntity_s* renderEntity ) const
{
	const idMaterial* spriteMaterial = R_GetSpriteMaterial( renderEntity );
	float width, height;
	R_GetSpriteDimensions( renderEntity, spriteMaterial, width, height );
	const idVec2 pivot = R_GetSpritePivot( renderEntity, spriteMaterial );

	const float maxHorizontal = Max( pivot.x, 1.0f - pivot.x ) * width;
	const float maxVertical = Max( pivot.y, 1.0f - pivot.y ) * height;
	const float radius = idMath::Sqrt( maxHorizontal * maxHorizontal + maxVertical * maxVertical );

	idBounds bounds;
	bounds.Zero();
	bounds.ExpandSelf( radius );
	return bounds;
}
