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
#include "RenderWorld_local.h"

/*
===============================================================================

	HUMANHEAD game portals

	Prey portals (hhPortal with a cameraTarget) join two areas that don't touch. The game's PVS
	and sound code need them as ordinary exit portals, the renderer must never flow a view or a
	light through them (portal_t::isGamePortal, see RenderWorld_portals.cpp).

	A game portal is one way: a portal_t in the source area leading into the destination area,
	with the winding of the portal entity's face. Handles follow the map's portals.

===============================================================================
*/

/*
===============
R_EntityRotation

Rotation of a map entity from its "rotation", "angle", "pitch" and "roll" keys,
the same way the game derives it when it spawns the entity
===============
*/
static idMat3 R_EntityRotation( const idDict& epairs )
{
	idMat3 rotation;
	if( epairs.GetMatrix( "rotation", "1 0 0 0 1 0 0 0 1", rotation ) )
	{
		return rotation;
	}

	idAngles angles( ang_zero );
	const float angle = epairs.GetFloat( "angle" );
	if( angle == -1.0f )
	{
		angles[0] = -90.0f;
	}
	else if( angle == -2.0f )
	{
		angles[0] = 90.0f;
	}
	else
	{
		angles[0] = epairs.GetFloat( "pitch" );
		angles[1] = angle;
		angles[2] = epairs.GetFloat( "roll" );
	}
	return angles.ToMat3();
}

/*
===============
idRenderWorldLocal::RegisterGamePortals
===============
*/
void idRenderWorldLocal::RegisterGamePortals( idMapFile* mapFile )
{
	// start over, a second call replaces the first one's portals
	soundGamePortals.Clear();	// points at the portals freed below, LevelInitSoundAreas() rebuilds it
	if( gamePortalInfos.Num() > 0 )
	{
		for( int i = 0; i < numPortalAreas; i++ )
		{
			portal_t** link = &portalAreas[i].portals;
			while( *link != NULL )
			{
				portal_t* p = *link;
				if( p->isGamePortal )
				{
					*link = p->next;
					delete p->w;
					R_StaticFree( p );
				}
				else
				{
					link = &p->next;
				}
			}
		}
		numInterAreaPortals = numMapInterAreaPortals;
		gamePortalInfos.Clear();
	}

	if( mapFile == NULL || portalAreas == NULL )
	{
		return;
	}

	struct source_t
	{
		gamePortalInfo_t	info;
		idVec3				points[4];
	};
	idList<source_t> sources;

	for( int i = 0; i < mapFile->GetNumEntities(); i++ )
	{
		const idMapEntity* entity = mapFile->GetEntity( i );
		const idDeclEntityDef* def = static_cast<const idDeclEntityDef*>( declManager->FindType( DECL_ENTITYDEF, entity->epairs.GetString( "classname" ), false ) );
		if( def == NULL || idStr::Icmp( def->dict.GetString( "spawnclass" ), "hhPortal" ) != 0 )
		{
			continue;
		}

		const char* cameraTarget = entity->epairs.GetString( "cameraTarget" );
		if( cameraTarget[0] == '\0' )
		{
			continue;
		}
		idMapEntity* target = mapFile->FindEntity( cameraTarget );
		if( target == NULL )
		{
			continue;
		}

		source_t src;
		src.info.name = entity->epairs.GetString( "name" );
		src.info.srcPosition = entity->epairs.GetVector( "origin", "0 0 0" );
		src.info.dstPosition = target->epairs.GetVector( "origin", "0 0 0" );
		src.info.srcArea = PointInArea( src.info.srcPosition );
		src.info.dstArea = PointInArea( src.info.dstPosition );
		if( src.info.srcArea < 0 || src.info.dstArea < 0 )
		{
			continue;
		}

		// the face of the portal: bounds from the entityDef, collapsed onto its local x = mins.x plane
		idBounds bounds;
		bounds.Clear();
		idVec3 size( 0.0f, 0.0f, 0.0f );
		if( def->dict.GetVector( "mins", NULL, bounds[0] ) && def->dict.GetVector( "maxs", NULL, bounds[1] ) )
		{
			if( bounds[0][0] > bounds[1][0] || bounds[0][1] > bounds[1][1] || bounds[0][2] > bounds[1][2] )
			{
				common->Printf( "Invalid bounds '%s'-'%s' on game portal '%s'\n", bounds[0].ToString(), bounds[1].ToString(), src.info.name.c_str() );
				continue;
			}
		}
		else if( def->dict.GetVector( "size", NULL, size ) )
		{
			if( size.x < 0.0f || size.y < 0.0f || size.z < 0.0f )
			{
				common->Printf( "Invalid size '%s' on game portal '%s'\n", size.ToString(), src.info.name.c_str() );
				continue;
			}
			bounds[0].Set( size.x * -0.5f, size.y * -0.5f, 0.0f );
			bounds[1].Set( size.x * 0.5f, size.y * 0.5f, size.z );
		}
		else
		{
			continue;
		}

		const idMat3 rotation = R_EntityRotation( entity->epairs );
		const float x = bounds[0].x;
		const idVec3 corners[4] =
		{
			idVec3( x, bounds[0].y, bounds[0].z ),
			idVec3( x, bounds[1].y, bounds[0].z ),
			idVec3( x, bounds[1].y, bounds[1].z ),
			idVec3( x, bounds[0].y, bounds[1].z )
		};
		for( int j = 0; j < 4; j++ )
		{
			src.points[j] = src.info.srcPosition + corners[j] * rotation;
		}

		sources.Append( src );
	}

	common->Printf( "%d game portals found\n", sources.Num() );
	if( sources.Num() == 0 )
	{
		return;
	}

	// grow the portal array, the map portals keep their handles
	doublePortal_t* grown = ( doublePortal_t* )R_ClearedStaticAlloc( ( numMapInterAreaPortals + sources.Num() ) * sizeof( grown[0] ) );
	if( numMapInterAreaPortals > 0 )
	{
		memcpy( grown, doublePortals, numMapInterAreaPortals * sizeof( grown[0] ) );
		for( int i = 0; i < numPortalAreas; i++ )
		{
			for( portal_t* p = portalAreas[i].portals; p != NULL; p = p->next )
			{
				p->doublePortal = grown + ( p->doublePortal - doublePortals );
			}
		}
	}
	if( doublePortals != NULL )
	{
		R_StaticFree( doublePortals );
	}
	doublePortals = grown;

	for( int i = 0; i < sources.Num(); i++ )
	{
		const source_t& src = sources[i];
		doublePortal_t* dp = &doublePortals[numMapInterAreaPortals + i];

		idWinding* w = new( TAG_RENDER_WINDING ) idWinding( 4 );
		w->SetNumPoints( 4 );
		for( int j = 0; j < 4; j++ )
		{
			( *w )[j][0] = src.points[j][0];
			( *w )[j][1] = src.points[j][1];
			( *w )[j][2] = src.points[j][2];
			( *w )[j][3] = 0.0f;
			( *w )[j][4] = 0.0f;
		}

		portal_t* p = ( portal_t* )R_ClearedStaticAlloc( sizeof( *p ) );
		p->intoArea = src.info.dstArea;
		p->doublePortal = dp;
		p->w = w;
		p->w->GetPlane( p->plane );
		p->isGamePortal = true;
		p->next = portalAreas[src.info.srcArea].portals;
		portalAreas[src.info.srcArea].portals = p;

		dp->portals[0] = p;
		dp->portals[1] = NULL;

		gamePortalInfos.Append( src.info );
	}
	numInterAreaPortals = numMapInterAreaPortals + sources.Num();

	// the new portals start open
	ClearPortalStates();
}

/*
===============
idRenderWorldLocal::FindGamePortal
===============
*/
qhandle_t idRenderWorldLocal::FindGamePortal( const char* name ) const
{
	for( int i = 0; i < gamePortalInfos.Num(); i++ )
	{
		if( gamePortalInfos[i].name.Icmp( name ) == 0 )
		{
			return numMapInterAreaPortals + i + 1;
		}
	}
	return 0;
}

/*
===============
idRenderWorldLocal::IsGamePortal
===============
*/
bool idRenderWorldLocal::IsGamePortal( qhandle_t handle ) const
{
	const int index = handle - 1;
	return index >= numMapInterAreaPortals && index < numInterAreaPortals;
}

/*
===============
idRenderWorldLocal::GetGamePortalSrc
===============
*/
idVec3 idRenderWorldLocal::GetGamePortalSrc( qhandle_t handle ) const
{
	if( !IsGamePortal( handle ) )
	{
		common->Error( "GetGamePortalSrc: %d is not a game portal handle (%d map portals, %d game portals)", handle, numMapInterAreaPortals, gamePortalInfos.Num() );
		return vec3_origin;
	}
	return gamePortalInfos[handle - 1 - numMapInterAreaPortals].srcPosition;
}

/*
===============
idRenderWorldLocal::GetGamePortalDst
===============
*/
idVec3 idRenderWorldLocal::GetGamePortalDst( qhandle_t handle ) const
{
	if( !IsGamePortal( handle ) )
	{
		common->Error( "GetGamePortalDst: %d is not a game portal handle (%d map portals, %d game portals)", handle, numMapInterAreaPortals, gamePortalInfos.Num() );
		return vec3_origin;
	}
	return gamePortalInfos[handle - 1 - numMapInterAreaPortals].dstPosition;
}

/*
===============
idRenderWorldLocal::NumGamePortalsInArea
===============
*/
int idRenderWorldLocal::NumGamePortalsInArea( int areaNum ) const
{
	if( areaNum < 0 || areaNum >= numPortalAreas )
	{
		return 0;
	}
	int count = 0;
	for( const portal_t* p = portalAreas[areaNum].portals; p != NULL; p = p->next )
	{
		if( p->isGamePortal )
		{
			count++;
		}
	}
	return count;
}

/*
===============
idRenderWorldLocal::GetGamePortal
===============
*/
exitPortal_t idRenderWorldLocal::GetGamePortal( int areaNum, int gamePortalNum )
{
	exitPortal_t ret;
	memset( &ret, 0, sizeof( ret ) );
	ret.areas[0] = areaNum;
	ret.areas[1] = -1;

	if( areaNum < 0 || areaNum >= numPortalAreas )
	{
		return ret;
	}

	int count = 0;
	for( const portal_t* p = portalAreas[areaNum].portals; p != NULL; p = p->next )
	{
		if( !p->isGamePortal )
		{
			continue;
		}
		if( count == gamePortalNum )
		{
			ret.areas[1] = p->intoArea;
			ret.w = p->w;
			ret.blockingBits = p->doublePortal->blockingBits;
			ret.portalHandle = p->doublePortal - doublePortals + 1;
			return ret;
		}
		count++;
	}
	return ret;
}

/*
===============
idRenderWorldLocal::DrawGamePortals

g_showGamePortals: green when the portal's area is in the current view's flood, red when not
===============
*/
void idRenderWorldLocal::DrawGamePortals( int mode, const idMat3& viewAxis )
{
	if( mode == 0 || tr.primaryView == NULL )
	{
		return;
	}

	for( int area = 0; area < numPortalAreas; area++ )
	{
		for( const portal_t* p = portalAreas[area].portals; p != NULL; p = p->next )
		{
			if( !p->isGamePortal || p->w == NULL )
			{
				continue;
			}

			const int handle = ( int )( p->doublePortal - doublePortals ) + 1;
			if( mode > 0 && mode != handle - numMapInterAreaPortals )
			{
				continue;
			}

			const gamePortalInfo_t& info = gamePortalInfos[handle - 1 - numMapInterAreaPortals];
			const bool seen = portalAreas[area].viewCount == tr.viewCount;
			const idVec4 color = seen ? idVec4( 0, 1, 0, 1 ) : idVec4( 1, 0, 0, 1 );

			const int numPoints = p->w->GetNumPoints();
			for( int j = 0; j < numPoints; j++ )
			{
				DebugLine( color, ( *p->w )[j].ToVec3(), ( *p->w )[( j + 1 ) % numPoints].ToVec3() );
			}
			DebugArrow( color, info.srcPosition, info.dstPosition, 10 );

			idStr bits;
			static const struct { int bit; const char* name; } names[] =
			{
				{ PS_BLOCK_VIEW, "VIEW" }, { PS_BLOCK_LOCATION, "LOCATION" }, { PS_BLOCK_AIR, "AIR" },
				{ PS_BLOCK_HAZARD, "HAZARD" }, { PS_BLOCK_SOUND, "SOUND" }
			};
			for( int j = 0; j < 5; j++ )
			{
				if( p->doublePortal->blockingBits & names[j].bit )
				{
					bits += idStr( bits.IsEmpty() ? "" : " " ) + "BLOCK_" + names[j].name;
				}
			}
			if( bits.IsEmpty() )
			{
				bits = "BLOCK_NONE";
			}
			idBounds b;
			p->w->GetBounds( b );
			DrawText( va( "%s: %s", info.name.c_str(), bits.c_str() ), idVec3( p->w->GetCenter().x, p->w->GetCenter().y, b[1][2] + 6.0f ), 0.25f, color, viewAxis );
		}
	}
}

/*
===============================================================================

	HUMANHEAD: sound areas

	Reconstructed from the retail binary. PrecalculateValidSoundAreas() floods
	from the listener area through the portals (and game portals), at most one
	closed door / air window deep, and records which areas can be reached, the
	distance to them and the size of their portals. Spatialize() uses this to
	skip the portal trace for emitters that cannot reach the listener.

	The game portals live in the portal list of the area that holds their
	source, they lead into the destination area. A sound in the destination
	area reaches the listener through them in reverse, that is what
	GetSoundPortal() lists for the destination area.

===============================================================================
*/
static const float SOUND_FLOW_MAX_DIST		= 23622.0f;		// 600 meters
static const float SOUND_FLOW_DOOR_DIST		= 150.0f;		// added for closed doors and for game portals
static const int SOUND_FLOW_MAX_DEPTH		= 10;

static float R_MaxExtent( const idBounds& b )
{
	float m = 0.0f;
	for( int i = 0; i < 3; i++ )
	{
		const float e = idMath::Fabs( b[1][i] - b[0][i] );
		if( e > m )
		{
			m = e;
		}
	}
	return m;
}

/*
==============
NumSoundPortalsInArea

the portals of the area, game portals excluded, plus the game portals that lead into it
==============
*/
int idRenderWorldLocal::NumSoundPortalsInArea( int areaNum )
{
	if( areaNum >= numPortalAreas || areaNum < 0 )
	{
		common->Error( "idRenderWorld::NumSoundPortalsInArea: bad areanum %i", areaNum );
	}

	int count = 0;
	for( const portal_t* p = portalAreas[areaNum].portals; p != NULL; p = p->next )
	{
		if( !p->isGamePortal )
		{
			count++;
		}
	}
	for( int i = 0; i < soundGamePortals.Num(); i++ )
	{
		if( soundGamePortals[i].portal->intoArea == areaNum )
		{
			count++;
		}
	}
	return count;
}

/*
==============
GetSoundPortal
==============
*/
exitPortal_t idRenderWorldLocal::GetSoundPortal( int areaNum, int portalNum )
{
	exitPortal_t ret;
	memset( &ret, 0, sizeof( ret ) );
	ret.areas[0] = areaNum;
	ret.areas[1] = -1;

	if( areaNum < 0 || areaNum >= numPortalAreas )
	{
		common->Error( "idRenderWorld::GetSoundPortal: areaNum out of range" );
		return ret;
	}

	int count = 0;
	for( const portal_t* p = portalAreas[areaNum].portals; p != NULL; p = p->next )
	{
		if( p->isGamePortal )
		{
			continue;
		}
		if( count++ == portalNum )
		{
			ret.areas[1] = p->intoArea;
			ret.w = p->w;
			ret.blockingBits = p->doublePortal->blockingBits;
			ret.portalHandle = p->doublePortal - doublePortals + 1;
			return ret;
		}
	}

	// the game portals that lead into this area come after the normal ones
	for( int i = 0; i < soundGamePortals.Num(); i++ )
	{
		const portal_t* p = soundGamePortals[i].portal;
		if( p->intoArea != areaNum )
		{
			continue;
		}
		if( count++ == portalNum )
		{
			ret.areas[0] = soundGamePortals[i].srcArea;
			ret.areas[1] = areaNum;
			ret.w = p->w;
			ret.blockingBits = p->doublePortal->blockingBits;
			ret.portalHandle = p->doublePortal - doublePortals + 1;
			return ret;
		}
	}

	common->Error( "idRenderWorld::GetSoundPortal: portalNum > numPortals" );
	return ret;
}

/*
==============
LevelInitSoundAreas

call after RegisterGamePortals()
==============
*/
void idRenderWorldLocal::LevelInitSoundAreas()
{
	LevelShutdownSoundAreas();

	numSoundAreas = numPortalAreas;

	validSoundAreas = new( TAG_RENDER ) byte[( ( numSoundAreas + 31 ) & ~31 ) >> 3];
	memset( validSoundAreas, 0, ( ( numSoundAreas + 31 ) & ~31 ) >> 3 );
	soundAreaDistance = new( TAG_RENDER ) float[numSoundAreas];
	memset( soundAreaDistance, 0, numSoundAreas * sizeof( float ) );
	soundAreaBounds = new( TAG_RENDER ) idBounds[numSoundAreas];
	for( int i = 0; i < numSoundAreas; i++ )
	{
		soundAreaBounds[i].Zero();
	}

	soundGamePortals.Clear();
	for( int a = 0; a < numPortalAreas; a++ )
	{
		for( const portal_t* p = portalAreas[a].portals; p != NULL; p = p->next )
		{
			if( p->isGamePortal )
			{
				soundGamePortal_t gp;
				gp.portal = p;
				gp.srcArea = a;
				soundGamePortals.Append( gp );
			}
		}
	}
}

/*
==============
LevelShutdownSoundAreas
==============
*/
void idRenderWorldLocal::LevelShutdownSoundAreas()
{
	delete[] validSoundAreas;
	validSoundAreas = NULL;
	delete[] soundAreaDistance;
	soundAreaDistance = NULL;
	delete[] soundAreaBounds;
	soundAreaBounds = NULL;
	numSoundAreas = 0;
	soundGamePortals.Clear();
}

bool idRenderWorldLocal::ValidSoundArea( const int area )
{
	if( validSoundAreas == NULL || area < 0 || area >= numSoundAreas )
	{
		return false;
	}
	return ( ( validSoundAreas[area >> 3] >> ( area & 7 ) ) & 1 ) != 0;
}

float idRenderWorldLocal::DistanceToSoundArea( const int area )
{
	if( soundAreaDistance == NULL || area < 0 || area >= numSoundAreas )
	{
		return 0.0f;
	}
	return soundAreaDistance[area];
}

float idRenderWorldLocal::MaxSoundAreaExtents( const int area )
{
	if( soundAreaBounds == NULL || area < 0 || area >= numSoundAreas )
	{
		return 0.0f;
	}
	return R_MaxExtent( soundAreaBounds[area] );
}

/*
==============
ExpandSoundAreaBounds
==============
*/
void idRenderWorldLocal::ExpandSoundAreaBounds( int area, const idWinding* w )
{
	idBounds b;
	w->GetBounds( b );
	idBounds& areaBounds = soundAreaBounds[area];
	for( int i = 0; i < 3; i++ )
	{
		if( areaBounds[0][i] > b[0][i] )
		{
			areaBounds[0][i] = b[0][i];
		}
		if( b[1][i] > areaBounds[1][i] )
		{
			areaBounds[1][i] = b[1][i];
		}
	}
}

/*
==============
SoundPortalFlow_r

source is where the flow came from in the current area, dist is the distance
travelled in doom units, numDoors the number of closed doors passed.
==============
*/
void idRenderWorldLocal::SoundPortalFlow_r( int stackDepth, const soundFlowTrace_t* prevStack, int area, float dist, int numDoors, const idVec3& source )
{
	if( dist >= SOUND_FLOW_MAX_DIST || stackDepth == SOUND_FLOW_MAX_DEPTH || numDoors > 1 )
	{
		return;
	}

	if( area < 0 || area >= numSoundAreas )
	{
		common->Error( "idRenderWorldLocal::SoundPortalFlow_r: bad currentArea (%i) at (%f %f %f)", area, source.x, source.y, source.z );
		return;
	}

	validSoundAreas[area >> 3] |= 1 << ( area & 7 );

	const float distMeters = dist * DOOM_TO_METERS;
	if( soundAreaDistance[area] == 0.0f || soundAreaDistance[area] > distMeters )
	{
		soundAreaDistance[area] = distMeters;
	}

	soundFlowTrace_t newStack;
	newStack.portalArea = area;
	newStack.prevStack = prevStack;

	const int numPortals = NumPortalsInArea( area );
	for( int p = 0; p < numPortals; p++ )
	{
		exitPortal_t re = GetPortal( area, p );

		ExpandSoundAreaBounds( area, re.w );

		if( re.blockingBits & PS_BLOCK_SOUND )
		{
			continue;
		}

		int		doors = 0;
		float	extra = 0.0f;
		if( re.blockingBits & ( PS_BLOCK_VIEW | PS_BLOCK_AIR ) )
		{
			doors = 1;
			extra = SOUND_FLOW_DOOR_DIST;
		}

		int otherArea = re.areas[0];
		if( re.areas[0] == area )
		{
			otherArea = re.areas[1];
		}

		const soundFlowTrace_t* prev;
		for( prev = prevStack; prev; prev = prev->prevStack )
		{
			if( prev->portalArea == otherArea )
			{
				break;
			}
		}
		if( prev )
		{
			continue;
		}

		if( IsGamePortal( re.portalHandle ) )
		{
			extra += SOUND_FLOW_DOOR_DIST;
			const idVec3 src = GetGamePortalSrc( re.portalHandle );
			const idVec3 dst = GetGamePortalDst( re.portalHandle );
			SoundPortalFlow_r( stackDepth + 1, &newStack, otherArea, dist + ( src - source ).LengthFast() + extra, numDoors + doors, dst );
		}
		else
		{
			const idVec3 center = re.w->GetCenter();
			SoundPortalFlow_r( stackDepth + 1, &newStack, otherArea, dist + ( center - source ).LengthFast() + extra, numDoors + doors, center );
		}
	}
}

/*
==============
PrecalculateValidSoundAreas

flood from the listener area, same as SoundPortalFlow_r() for the first area
==============
*/
void idRenderWorldLocal::PrecalculateValidSoundAreas( const idVec3 listenerPosition, const int listenerArea )
{
	// the area count changes when a deathwalk area is appended
	if( validSoundAreas == NULL || numSoundAreas != numPortalAreas )
	{
		if( portalAreas == NULL )
		{
			return;
		}
		LevelInitSoundAreas();
	}

	memset( validSoundAreas, 0, ( ( numSoundAreas + 31 ) & ~31 ) >> 3 );
	memset( soundAreaDistance, 0, numSoundAreas * sizeof( float ) );
	for( int i = 0; i < numSoundAreas; i++ )
	{
		soundAreaBounds[i].Zero();
	}

	if( listenerArea < 0 || listenerArea >= numSoundAreas )
	{
		common->Error( "idRenderWorldLocal::SoundPortalFlow_r: bad currentArea (%i) at (%f %f %f)", listenerArea, listenerPosition.x, listenerPosition.y, listenerPosition.z );
		return;
	}

	validSoundAreas[listenerArea >> 3] |= 1 << ( listenerArea & 7 );
	soundAreaDistance[listenerArea] = 0.0f;

	soundFlowTrace_t stack;
	stack.portalArea = listenerArea;
	stack.prevStack = NULL;

	const int numPortals = NumPortalsInArea( listenerArea );
	for( int p = 0; p < numPortals; p++ )
	{
		exitPortal_t re = GetPortal( listenerArea, p );

		ExpandSoundAreaBounds( listenerArea, re.w );

		if( re.blockingBits & PS_BLOCK_SOUND )
		{
			continue;
		}

		int		doors = 0;
		float	extra = 0.0f;
		if( re.blockingBits & ( PS_BLOCK_VIEW | PS_BLOCK_AIR ) )
		{
			doors = 1;
			extra = SOUND_FLOW_DOOR_DIST;
		}

		int otherArea = re.areas[0];
		if( re.areas[0] == listenerArea )
		{
			otherArea = re.areas[1];
		}

		if( IsGamePortal( re.portalHandle ) )
		{
			extra += SOUND_FLOW_DOOR_DIST;
			const idVec3 src = GetGamePortalSrc( re.portalHandle );
			const idVec3 dst = GetGamePortalDst( re.portalHandle );
			SoundPortalFlow_r( 1, &stack, otherArea, ( src - listenerPosition ).LengthFast() + extra, doors, dst );
		}
		else
		{
			const idVec3 center = re.w->GetCenter();
			SoundPortalFlow_r( 1, &stack, otherArea, ( center - listenerPosition ).LengthFast() + extra, doors, center );
		}
	}
}

/*
==============
DrawValidSoundAreas

debug view, not reconstructed from the retail binary
==============
*/
void idRenderWorldLocal::DrawValidSoundAreas( const idVec3& source, const idMat3& viewAxis )
{
	for( int a = 0; a < numPortalAreas; a++ )
	{
		if( !ValidSoundArea( a ) )
		{
			continue;
		}
		for( const portal_t* p = portalAreas[a].portals; p != NULL; p = p->next )
		{
			if( p->w == NULL )
			{
				continue;
			}
			const idVec4 color = ValidSoundArea( p->intoArea ) ? idVec4( 0, 1, 0, 1 ) : idVec4( 1, 0, 0, 1 );
			const int n = p->w->GetNumPoints();
			for( int j = 0; j < n; j++ )
			{
				DebugLine( color, ( *p->w )[j].ToVec3(), ( *p->w )[( j + 1 ) % n].ToVec3() );
			}
		}
	}
}
