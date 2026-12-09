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

===========================================================================
*/

#include "precompiled.h"
#pragma hdrstop

#include "RenderCommon.h"
#include "Model_local.h"

/*
===============================================================================

	HUMANHEAD beam model

	One surface per beam in the hhDeclBeam (a ribbon of numNodes-1 segments),
	followed by up to two end quads per beam (origin / end). Node positions are
	entity local, one hhBeamNodes_t per beam in renderEntity_t::beamNodes.

	Ribbons face the camera unless the beam is declared flat, in which case they
	lie in the plane spanned by the segment and the entity's local up axis.

===============================================================================
*/

/*
===============
hhRenderModelBeam::InitFromFile
===============
*/
void hhRenderModelBeam::InitFromFile( const char* fileName )
{
	name = fileName;

	// the game normally supplies renderEntity_t::declBeam, this is the fallback for plain "model" keys
	idStr declName = fileName;
	declName.StripFileExtension();
	if( declName.Icmpn( "beams/", 6 ) == 0 )
	{
		declName = declName.Right( declName.Length() - 6 );
	}
	declBeam = declManager->FindBeam( declName, false );
	if( declBeam == NULL )
	{
		declBeam = declManager->FindBeam( fileName, false );
	}
	purged = false;
}

/*
===============
hhRenderModelBeam::IsDynamicModel
===============
*/
dynamicModel_t hhRenderModelBeam::IsDynamicModel() const
{
	return DM_CONTINUOUS;	// regenerate for every view
}

/*
===============
hhRenderModelBeam::DeclFor
===============
*/
const hhDeclBeam* hhRenderModelBeam::DeclFor( const struct renderEntity_s* ent ) const
{
	const hhDeclBeam* decl = ( ent != NULL && ent->declBeam != NULL ) ? ent->declBeam : declBeam;
	if( decl == NULL || decl->numBeams < 1 || decl->numNodes < 2 )
	{
		return NULL;
	}
	return decl;
}

/*
===============
hhRenderModelBeam::Bounds
===============
*/
idBounds hhRenderModelBeam::Bounds( const struct renderEntity_s* ent ) const
{
	idBounds b;
	b.Zero();

	const hhDeclBeam* decl = DeclFor( ent );
	if( decl == NULL || ent->beamNodes == NULL )
	{
		b.ExpandSelf( 8.0f );
		return b;
	}

	b.Clear();
	for( int i = 0; i < decl->numBeams; i++ )
	{
		float extent = decl->thickness[i] * 0.5f;
		for( int j = 0; j < 2; j++ )
		{
			if( decl->quadShader[i][j] != NULL )
			{
				extent = idMath::Fmax( extent, decl->quadSize[i][j] * 0.5f * idMath::SQRT_TWO );
			}
		}
		for( int n = 0; n < decl->numNodes; n++ )
		{
			idBounds nb( ent->beamNodes[i].nodes[n] );
			nb.ExpandSelf( extent );
			b += nb;
		}
	}
	return b;
}

/*
===============
R_BeamFillQuad
===============
*/
static void R_BeamSetVert( idDrawVert& v, const idVec3& xyz, float s, float t )
{
	v.Clear();
	v.xyz = xyz;
	v.SetTexCoord( s, t );
	v.color[0] = v.color[1] = v.color[2] = v.color[3] = 255;
}

static void R_BeamSetQuadIndexes( srfTriangles_t* tri, int firstVert, int firstIndex )
{
	tri->indexes[firstIndex + 0] = firstVert + 0;
	tri->indexes[firstIndex + 1] = firstVert + 2;
	tri->indexes[firstIndex + 2] = firstVert + 1;
	tri->indexes[firstIndex + 3] = firstVert + 2;
	tri->indexes[firstIndex + 4] = firstVert + 3;
	tri->indexes[firstIndex + 5] = firstVert + 1;
}

/*
===============
hhRenderModelBeam::InstantiateDynamicModel
===============
*/
idRenderModel* hhRenderModelBeam::InstantiateDynamicModel( const struct renderEntity_s* ent, const viewDef_t* view, idRenderModel* cachedModel )
{
	if( cachedModel != NULL )
	{
		delete cachedModel;
		cachedModel = NULL;
	}

	const hhDeclBeam* decl = DeclFor( ent );
	if( ent == NULL || view == NULL || decl == NULL || ent->beamNodes == NULL )
	{
		return NULL;
	}

	// view position and orientation in entity space
	idVec3 localView = ( view->renderView.vieworg - ent->origin ) * ent->axis.Transpose();
	idVec3 localViewUp = view->renderView.viewaxis[2] * ent->axis.Transpose();
	idVec3 localViewRight = view->renderView.viewaxis[1] * ent->axis.Transpose();

	idRenderModelStatic* staticModel = new( TAG_MODEL ) idRenderModelStatic;
	staticModel->InitEmpty( name );

	int surfaceId = 0;
	idBounds modelBounds;
	modelBounds.Clear();

	const int numSegments = decl->numNodes - 1;

	// ribbons
	for( int b = 0; b < decl->numBeams; b++ )
	{
		const idVec3* nodes = ent->beamNodes[b].nodes;
		const float halfWidth = decl->thickness[b] * 0.5f;

		srfTriangles_t* tri = R_AllocStaticTriSurf();
		R_AllocStaticTriSurfVerts( tri, 4 * numSegments );
		R_AllocStaticTriSurfIndexes( tri, 6 * numSegments );

		for( int s = 0; s < numSegments; s++ )
		{
			const idVec3& start = nodes[s];
			const idVec3& end = nodes[s + 1];
			idVec3 dir = end - start;

			idVec3 side;
			if( decl->bFlat[b] )
			{
				side.Cross( dir, idVec3( 0.0f, 0.0f, 1.0f ) );
			}
			else
			{
				side.Cross( dir, ( start + end ) * 0.5f - localView );
			}
			if( side.LengthSqr() < 1e-8f )
			{
				// segment points at the camera (or straight up when flat), fall back to the view up
				side = localViewUp;
			}
			side.Normalize();

			float w0 = halfWidth, w1 = halfWidth;
			if( decl->bTaperEndPoints[b] )
			{
				// widths fall off linearly to zero at both ends of the beam
				w0 *= idMath::Fmin( 1.0f, idMath::Fmin( ( float )s, ( float )( numSegments - s ) ) / ( float )numSegments * 2.0f );
				w1 *= idMath::Fmin( 1.0f, idMath::Fmin( ( float )( s + 1 ), ( float )( numSegments - s - 1 ) ) / ( float )numSegments * 2.0f );
			}

			const int v = s * 4;
			// texture coordinates run 0..1 along the whole beam
			const float t0 = ( float )s / ( float )numSegments;
			const float t1 = ( float )( s + 1 ) / ( float )numSegments;
			R_BeamSetVert( tri->verts[v + 0], start - side * w0, t0, 0.0f );
			R_BeamSetVert( tri->verts[v + 1], start + side * w0, t0, 1.0f );
			R_BeamSetVert( tri->verts[v + 2], end - side * w1, t1, 0.0f );
			R_BeamSetVert( tri->verts[v + 3], end + side * w1, t1, 1.0f );
			R_BeamSetQuadIndexes( tri, v, s * 6 );
		}
		tri->numVerts = 4 * numSegments;
		tri->numIndexes = 6 * numSegments;
		R_BoundTriSurf( tri );
		modelBounds.AddBounds( tri->bounds );

		modelSurface_t surf;
		surf.geometry = tri;
		surf.id = surfaceId++;
		surf.shader = decl->shader[b] != NULL ? decl->shader[b] : tr.defaultMaterial;
		staticModel->AddSurface( surf );
	}

	// end quads
	for( int b = 0; b < decl->numBeams; b++ )
	{
		for( int e = 0; e < 2; e++ )
		{
			if( decl->quadShader[b][e] == NULL )
			{
				continue;
			}

			const idVec3& center = ( e == 0 ) ? ent->beamNodes[b].nodes[0] : ent->beamNodes[b].nodes[decl->numNodes - 1];
			const idVec3 up = localViewUp * ( decl->quadSize[b][e] * 0.5f );
			const idVec3 right = localViewRight * ( decl->quadSize[b][e] * 0.5f );

			srfTriangles_t* tri = R_AllocStaticTriSurf();
			R_AllocStaticTriSurfVerts( tri, 4 );
			R_AllocStaticTriSurfIndexes( tri, 6 );
			R_BeamSetVert( tri->verts[0], center - right - up, 0.0f, 0.0f );
			R_BeamSetVert( tri->verts[1], center - right + up, 0.0f, 1.0f );
			R_BeamSetVert( tri->verts[2], center + right - up, 1.0f, 0.0f );
			R_BeamSetVert( tri->verts[3], center + right + up, 1.0f, 1.0f );
			R_BeamSetQuadIndexes( tri, 0, 0 );
			tri->numVerts = 4;
			tri->numIndexes = 6;
			R_BoundTriSurf( tri );
			modelBounds.AddBounds( tri->bounds );

			modelSurface_t surf;
			surf.geometry = tri;
			surf.id = surfaceId++;
			surf.shader = decl->quadShader[b][e];
			staticModel->AddSurface( surf );
		}
	}

	staticModel->bounds = modelBounds;
	return staticModel;
}
