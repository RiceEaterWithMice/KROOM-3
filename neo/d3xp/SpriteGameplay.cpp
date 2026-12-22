/*
===========================================================================

Doom 3 BFG Edition GPL Source Code
Copyright (C) 1993-2012 id Software LLC, a ZeniMax Media company.
Copyright (C) 2026 Justin Marshall.

This file is part of the Doom 3 BFG Edition GPL Source Code.

Doom 3 BFG Edition Source Code is free software: you can redistribute it
and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation, either version 3 of the License,
or (at your option) any later version.

===========================================================================
*/

#include "precompiled.h"
#pragma hdrstop

#include "Game_local.h"
#include "SpriteGameplay.h"


const idEventDef EV_Sprite_GetBillboard( "getBillboardSprite", NULL, 'e' );
const idEventDef EV_Sprite_ClearBillboard( "clearBillboardSprite", NULL );
const idEventDef EV_Sprite_SetAnimationMapping( "setBillboardSpriteAnimationMapping", "ss" );
const idEventDef EV_Sprite_SetStateMapping( "setBillboardSpriteStateMapping", "ss" );
const idEventDef EV_Sprite_ClearAnimationMappings( "clearBillboardSpriteAnimationMappings", NULL );

const idEventDef EV_Sprite_GetView( "getViewSpriteEntity", NULL, 'e' );
const idEventDef EV_Sprite_GetWorld( "getWorldSpriteEntity", NULL, 'e' );
const idEventDef EV_Sprite_ClearView( "clearViewSprite", NULL );
const idEventDef EV_Sprite_ClearWorld( "clearWorldSprite", NULL );

/*
===============================================================================

idSpriteAnimationState

===============================================================================
*/

idSpriteAnimationState::idSpriteAnimationState()
{
	owner = NULL;
	visual = NULL;
	thread = NULL;
	defaultDamageScale = 1.0f;
	animBlendFrames = 0;
	lastAnimBlendFrames = 0;
	disabled = false;
	idleAnim = true;
	cycle = true;
}

idSpriteAnimationState::~idSpriteAnimationState()
{
	Shutdown();
}

void idSpriteAnimationState::Init( idActor* actor, idSpriteVisual* spriteVisual, const idDict& args )
{
	owner = actor;
	visual = spriteVisual;
	defaultSpriteDecl = args.GetString( "sprite", "" );
	animationMappings.Clear();
	stateMappings.Clear();
	damageZoneNames.Clear();
	damageZoneScales.Clear();
	defaultDamageScale = 1.0f;
	stateName.Clear();
	animationName.Clear();
	animBlendFrames = 0;
	lastAnimBlendFrames = 0;
	disabled = false;
	idleAnim = true;
	cycle = true;
	LoadMappings( args );

	// Pre-register every region referenced by the default and mapped clips so
	// damage-location integers are independent of which region is hit first.
	RegisterDamageZonesForDeclaration( defaultSpriteDecl.c_str() );
	for( int i = 0; i < animationMappings.Num(); i++ )
	{
		RegisterDamageZonesForDeclaration( animationMappings[i].spriteDecl.c_str() );
	}
	for( int i = 0; i < stateMappings.Num(); i++ )
	{
		RegisterDamageZonesForDeclaration( stateMappings[i].spriteDecl.c_str() );
	}

	RefreshVisual();
}

void idSpriteAnimationState::Shutdown()
{
	if( thread )
	{
		thread->EndThread();
		delete thread;
		thread = NULL;
	}
}

void idSpriteAnimationState::RefreshVisual()
{
	if( !visual || !visual->GetEntity() )
	{
		return;
	}

	if( stateName.Length() )
	{
		const char* declaration = GetMappedDeclaration( stateName.c_str(), true );
		if( declaration )
		{
			SelectDeclaration( declaration, false, true );
			return;
		}
	}

	if( animationName.Length() )
	{
		const char* declaration = GetMappedDeclaration( animationName.c_str(), true );
		if( declaration )
		{
			SelectDeclaration( declaration, cycle, false );
			return;
		}
	}

	if( idleAnim && defaultSpriteDecl.Length() )
	{
		SelectDeclaration( defaultSpriteDecl.c_str(), true, true );
	}
}

void idSpriteAnimationState::SetVisual( idActor* actor, idSpriteVisual* spriteVisual )
{
	owner = actor;
	visual = spriteVisual;
}

void idSpriteAnimationState::LoadMappings( const idDict& args )
{
	const char* animationPrefix = "sprite_anim_";
	const char* statePrefix = "sprite_state_";
	const int animationPrefixLength = idStr::Length( animationPrefix );
	const int statePrefixLength = idStr::Length( statePrefix );

	const idKeyValue* key = args.MatchPrefix( animationPrefix );
	while( key )
	{
		const char* suffix = key->GetKey().c_str() + animationPrefixLength;
		AddMapping( animationMappings, suffix, key->GetValue().c_str() );
		key = args.MatchPrefix( animationPrefix, key );
	}

	key = args.MatchPrefix( statePrefix );
	while( key )
	{
		const char* suffix = key->GetKey().c_str() + statePrefixLength;
		AddMapping( stateMappings, suffix, key->GetValue().c_str() );
		key = args.MatchPrefix( statePrefix, key );
	}
}

void idSpriteAnimationState::AddMapping( idList<spriteAnimationMapping_t>& mappings, const char* name, const char* spriteDecl )
{
	if( !name || !name[0] || !spriteDecl || !spriteDecl[0] )
	{
		return;
	}

	// Accept old channel-prefixed keys as aliases, but all sprite mappings
	// still resolve to one full-body visual state.
	const char* normalizedName = name;
	static const char* channelPrefixes[] =
	{
		"all_", "torso_", "legs_", "head_", "eyelids_"
	};
	for( int i = 0; i < sizeof( channelPrefixes ) / sizeof( channelPrefixes[0] ); i++ )
	{
		const int prefixLength = idStr::Length( channelPrefixes[i] );
		if( strncmp( normalizedName, channelPrefixes[i], prefixLength ) == 0 )
		{
			normalizedName += prefixLength;
			break;
		}
	}

	for( int i = 0; i < mappings.Num(); i++ )
	{
		if( mappings[i].name.Icmp( normalizedName ) == 0 )
		{
			mappings[i].spriteDecl = spriteDecl;
			return;
		}
	}

	spriteAnimationMapping_t mapping;
	mapping.name = normalizedName;
	mapping.spriteDecl = spriteDecl;
	mappings.Append( mapping );
}

const char* idSpriteAnimationState::FindMapping( const idList<spriteAnimationMapping_t>& mappings, const char* name ) const
{
	if( !name || !name[0] )
	{
		return NULL;
	}

	for( int i = 0; i < mappings.Num(); i++ )
	{
		if( mappings[i].name.Icmp( name ) == 0 )
		{
			return mappings[i].spriteDecl.c_str();
		}
	}
	return NULL;
}

const char* idSpriteAnimationState::GetMappedDeclaration( const char* name, bool stateMapping ) const
{
	const char* mapping = stateMapping ? FindMapping( stateMappings, name ) : FindMapping( animationMappings, name );
	if( !mapping && stateMapping )
	{
		mapping = FindMapping( animationMappings, name );
	}
	return mapping;
}

bool idSpriteAnimationState::SelectDeclaration( const char* declaration, bool loop, bool useDeclPlayback )
{
	if( !declaration || !declaration[0] )
	{
		return false;
	}
	if( !visual )
	{
		return false;
	}

	idSpriteEntity* sprite = visual->GetEntity();
	if( !sprite || !sprite->SetSprite( declaration ) )
	{
		return false;
	}

	if( !useDeclPlayback )
	{
		sprite->SetPlaybackMode( loop ? SPRITE_PLAYBACK_LOOP : SPRITE_PLAYBACK_ONCE );
	}
	sprite->Play( true );
	cycle = useDeclPlayback ? ( sprite->GetSprite()->GetPlaybackMode() != SPRITE_PLAYBACK_ONCE ) : loop;
	return true;
}

bool idSpriteAnimationState::SetState( const char* newStateName, int blendFrames )
{
	if( !owner || !newStateName || !newStateName[0] )
	{
		return false;
	}

	const function_t* function = owner->GetScriptFunction( newStateName );
	if( !function )
	{
		gameLocal.Error( "Can't find sprite state '%s' on '%s'", newStateName, owner->GetName() );
		return false;
	}

	stateName = newStateName;
	animationName.Clear();
	animBlendFrames = blendFrames;
	lastAnimBlendFrames = blendFrames;
	disabled = false;
	idleAnim = false;

	const char* declaration = GetMappedDeclaration( newStateName, true );
	if( declaration )
	{
		SelectDeclaration( declaration, false, true );
	}

	if( !thread )
	{
		thread = new idThread();
		thread->ManualDelete();
		thread->ManualControl();
		thread->SetThreadName( owner->GetName() );
	}
	else
	{
		thread->EndThread();
	}

	thread->CallFunction( owner, function, true );
	return true;
}

void idSpriteAnimationState::UpdateState()
{
	if( disabled || !thread )
	{
		return;
	}

	thread->Execute();
}

bool idSpriteAnimationState::PlayAnimation( const char* animation, bool loop )
{
	const char* declaration = FindMapping( animationMappings, animation );
	if( !declaration )
	{
		return false;
	}

	stateName.Clear();
	animationName = animation;
	animBlendFrames = 0;
	lastAnimBlendFrames = 0;
	idleAnim = false;
	disabled = false;
	return SelectDeclaration( declaration, loop, false );
}

bool idSpriteAnimationState::PlayIdleAnimation( const char* animation )
{
	const char* declaration = GetMappedDeclaration( animation, true );
	if( !declaration )
	{
		declaration = FindMapping( animationMappings, animation );
	}

	if( declaration )
	{
		stateName.Clear();
		animationName = animation;
		idleAnim = true;
		disabled = false;
		animBlendFrames = 0;
		lastAnimBlendFrames = 0;
		return SelectDeclaration( declaration, false, true );
	}

	BecomeIdle();
	return visual && visual->GetEntity() != NULL;
}

void idSpriteAnimationState::Stop( int blendFrames )
{
	stateName.Clear();
	idleAnim = false;
	animBlendFrames = 0;
	lastAnimBlendFrames = blendFrames;
	cycle = false;
	animationName.Clear();
	if( visual && visual->GetEntity() )
	{
		visual->GetEntity()->Stop();
	}
}

void idSpriteAnimationState::BecomeIdle()
{
	stateName.Clear();
	animationName.Clear();
	idleAnim = true;
	disabled = false;
	animBlendFrames = 0;
	lastAnimBlendFrames = 0;
	cycle = true;

	if( defaultSpriteDecl.Length() )
	{
		SelectDeclaration( defaultSpriteDecl.c_str(), true, true );
	}
}

void idSpriteAnimationState::Reset()
{
	BecomeIdle();
}

void idSpriteAnimationState::Enable( int blendFrames )
{
	if( disabled )
	{
		disabled = false;
		animBlendFrames = blendFrames;
		lastAnimBlendFrames = blendFrames;
		if( stateName.Length() )
		{
			const idStr previousState = stateName;
			SetState( previousState.c_str(), blendFrames );
		}
	}
}

void idSpriteAnimationState::Disable()
{
	disabled = true;
	idleAnim = false;
}

bool idSpriteAnimationState::Disabled() const
{
	return disabled;
}

bool idSpriteAnimationState::IsIdle() const
{
	return idleAnim;
}

bool idSpriteAnimationState::AnimDone( int blendFrames ) const
{
	if( disabled || !visual || !visual->GetEntity() )
	{
		return true;
	}
	if( cycle )
	{
		return false;
	}
	return !visual->GetEntity()->IsPlaying();
}

bool idSpriteAnimationState::InState( const char* checkState ) const
{
	return checkState && stateName.Icmp( checkState ) == 0;
}

bool idSpriteAnimationState::HasAnimation( const char* animation ) const
{
	return FindMapping( animationMappings, animation ) != NULL ||
		FindMapping( stateMappings, animation ) != NULL;
}

const char* idSpriteAnimationState::GetState() const
{
	return stateName.Length() ? stateName.c_str() : "";
}

float idSpriteAnimationState::GetAnimationLength( const char* animationName ) const
{
	const char* declaration = GetMappedDeclaration( animationName, false );
	if( !declaration )
	{
		declaration = GetMappedDeclaration( animationName, true );
	}
	if( !declaration )
	{
		return 0.0f;
	}

	const idDeclSprite* spriteDecl = static_cast<const idDeclSprite*>(
		declManager->FindType( DECL_SPRITE, declaration, false ) );
	if( !spriteDecl || spriteDecl->GetState() != DS_PARSED )
	{
		return 0.0f;
	}

	const float frameRate = spriteDecl->GetFrameRate();
	return frameRate > 0.0f ? spriteDecl->GetFrameCount() / frameRate : 0.0f;
}

animFlags_t idSpriteAnimationState::GetAnimFlags() const
{
	animFlags_t flags;
	memset( &flags, 0, sizeof( flags ) );
	return flags;
}

void idSpriteAnimationState::SetBlendFrames( int frames )
{
	animBlendFrames = frames;
	lastAnimBlendFrames = frames;
}

int idSpriteAnimationState::GetBlendFrames() const
{
	return animBlendFrames;
}

jointHandle_t idSpriteAnimationState::GetJointHandle( const char* jointname )
{
	if( !jointname || !jointname[0] )
	{
		return INVALID_JOINT;
	}

	for( int i = 0; i < jointNames.Num(); i++ )
	{
		if( !jointNames[i].Icmp( jointname ) )
		{
			return ( jointHandle_t )i;
		}
	}

	// Handles are stable name-table indices, not offsets into one clip.
	if( jointNames.Num() >= 32767 )
	{
		return INVALID_JOINT;
	}

	jointNames.Append( jointname );
	return ( jointHandle_t )( jointNames.Num() - 1 );
}

const char* idSpriteAnimationState::GetJointName( jointHandle_t jointHandle ) const
{
	if( jointHandle < 0 || jointHandle >= jointNames.Num() )
	{
		return "";
	}
	return jointNames[jointHandle].c_str();
}

bool idSpriteAnimationState::GetJointWorldTransform( jointHandle_t jointHandle, int currentTime, idVec3& origin, idMat3& axis )
{
	(void)currentTime;

	if( jointHandle < 0 || jointHandle >= jointNames.Num() ||
		owner == NULL || owner->GetPhysics() == NULL )
	{
		return false;
	}

	idSpriteEntity* sprite = visual ? visual->GetEntity() : NULL;
	const char* declarationName = NULL;

	if( sprite && sprite->GetSprite() )
	{
		declarationName = sprite->GetSprite()->GetName();
	}
	else if( stateName.Length() )
	{
		declarationName = GetMappedDeclaration( stateName.c_str(), true );
	}
	else if( animationName.Length() )
	{
		declarationName = FindMapping( animationMappings, animationName.c_str() );
	}

	if( !declarationName || !declarationName[0] )
	{
		declarationName = defaultSpriteDecl.c_str();
	}

	const idDeclSprite* declaration = declarationName && declarationName[0] ?
		static_cast<const idDeclSprite*>( declManager->FindType( DECL_SPRITE, declarationName, false ) ) : NULL;
	if( !declaration || declaration->GetState() != DS_PARSED )
	{
		return false;
	}

	const int frame = sprite ? sprite->GetCurrentFrame() : 0;
	idVec2 anchor;
	if( !declaration->GetAnchorPosition( jointNames[jointHandle].c_str(), frame, anchor ) )
	{
		return false;
	}

	float width = 16.0f;
	float height = 16.0f;
	if( sprite )
	{
		sprite->GetSpriteWorldSize( width, height );
	}
	else
	{
		const idMaterial* material = declaration->GetMaterial();
		if( material )
		{
			int pixelWidth = 0;
			int pixelHeight = 0;
			if( material->GetSpriteFrameSize( pixelWidth, pixelHeight ) )
			{
				width = ( float )pixelWidth;
				height = ( float )pixelHeight;
			}
			float unitsPerPixel = material->GetSpriteUnitsPerPixel();
			if( unitsPerPixel <= 0.0f )
			{
				unitsPerPixel = 1.0f;
			}
			width *= unitsPerPixel;
			height *= unitsPerPixel;
		}

		// Match idSpriteVisual's prefixed size overrides before its child exists.
		const float explicitWidth = owner->spawnArgs.GetFloat( "sprite_width", "0" );
		const float explicitHeight = owner->spawnArgs.GetFloat( "sprite_height", "0" );
		if( explicitWidth > 0.0f && explicitHeight > 0.0f )
		{
			width = explicitWidth;
			height = explicitHeight;
		}
		else if( explicitWidth > 0.0f && width > 0.0f )
		{
			height *= explicitWidth / width;
			width = explicitWidth;
		}
		else if( explicitHeight > 0.0f && height > 0.0f )
		{
			width *= explicitHeight / height;
			height = explicitHeight;
		}
	}

	const idVec2& pivot = declaration->GetPivot();
	renderEntity_t* ownerRenderEntity = owner->GetRenderEntity();
	if( ownerRenderEntity == NULL )
	{
		return false;
	}
	axis = ownerRenderEntity->axis;

	idVec3 right = axis[1];
	idVec3 up = axis[2];
	if( right.Normalize() <= 0.0001f || up.Normalize() <= 0.0001f )
	{
		return false;
	}

	// The visual child is bound to the owner, so its physics origin is a
	// local bind offset. Resolve it through the same render transform used by
	// ordinary entity binding, including actor facing and visual offsets.
	// This also works before the child is spawned: gameplay attachments may
	// request joints during the owner's Spawn().
	idVec3 localOffset = vec3_zero;
	if( sprite && sprite->GetPhysics() )
	{
		localOffset = sprite->GetPhysics()->GetOrigin();
	}
	else
	{
		owner->spawnArgs.GetVector( "sprite_offset", "0 0 0", localOffset );
	}
	origin = ownerRenderEntity->origin + localOffset * ownerRenderEntity->axis;
	origin += right * ( ( anchor.x - pivot.x ) * width );
	origin += up * ( ( pivot.y - anchor.y ) * height );
	return true;
}

/*
================
idSpriteAnimationState::RegisterDamageZonesForDeclaration
================
*/
void idSpriteAnimationState::RegisterDamageZonesForDeclaration( const char* declarationName )
{
	if( !declarationName || !declarationName[0] )
	{
		return;
	}

	const idDecl* decl = declManager->FindType( DECL_SPRITE, declarationName, false );
	const idDeclSprite* spriteDecl = static_cast<const idDeclSprite*>( decl );
	if( !spriteDecl || spriteDecl->GetState() != DS_PARSED )
	{
		return;
	}

	for( int i = 0; i < spriteDecl->GetDamageZoneCount(); i++ )
	{
		FindDamageZoneHandle( spriteDecl->GetDamageZoneName( i ) );
	}
}

/*
================
idSpriteAnimationState::FindDamageZoneHandle
================
*/
int idSpriteAnimationState::FindDamageZoneHandle( const char* name )
{
	if( !name || !name[0] )
	{
		return INVALID_JOINT;
	}

	for( int i = 0; i < damageZoneNames.Num(); i++ )
	{
		if( !damageZoneNames[i].Icmp( name ) )
		{
			return i;
		}
	}

	if( damageZoneNames.Num() >= 32767 )
	{
		return INVALID_JOINT;
	}

	damageZoneNames.Append( name );
	damageZoneScales.Append( owner ? owner->spawnArgs.GetFloat(
		va( "damage_scale %s", name ), va( "%f", defaultDamageScale ) ) : defaultDamageScale );
	return damageZoneNames.Num() - 1;
}

/*
================
idSpriteAnimationState::GetDamageLocation
================
*/
int idSpriteAnimationState::GetDamageLocation( const idVec3& point, int fallbackLocation )
{
	if( owner == NULL )
	{
		return fallbackLocation;
	}

	idSpriteEntity* sprite = visual ? visual->GetEntity() : NULL;
	const char* declarationName = NULL;
	if( sprite && sprite->GetSprite() )
	{
		declarationName = sprite->GetSprite()->GetName();
	}
	else if( stateName.Length() )
	{
		declarationName = GetMappedDeclaration( stateName.c_str(), true );
	}
	else if( animationName.Length() )
	{
		declarationName = FindMapping( animationMappings, animationName.c_str() );
	}
	if( !declarationName || !declarationName[0] )
	{
		declarationName = defaultSpriteDecl.c_str();
	}

	const idDeclSprite* declaration = declarationName && declarationName[0] ?
		static_cast<const idDeclSprite*>( declManager->FindType( DECL_SPRITE, declarationName, false ) ) : NULL;
	if( !declaration || declaration->GetState() != DS_PARSED )
	{
		return fallbackLocation;
	}

	RegisterDamageZonesForDeclaration( declarationName );
	const int frame = sprite ? sprite->GetCurrentFrame() : 0;
	float width = 16.0f;
	float height = 16.0f;
	if( sprite )
	{
		sprite->GetSpriteWorldSize( width, height );
	}
	else
	{
		const idMaterial* material = declaration->GetMaterial();
		if( material )
		{
			int pixelWidth = 0;
			int pixelHeight = 0;
			if( material->GetSpriteFrameSize( pixelWidth, pixelHeight ) )
			{
				width = ( float )pixelWidth;
				height = ( float )pixelHeight;
			}
			float unitsPerPixel = material->GetSpriteUnitsPerPixel();
			if( unitsPerPixel <= 0.0f )
			{
				unitsPerPixel = 1.0f;
			}
			width *= unitsPerPixel;
			height *= unitsPerPixel;
		}

		const float explicitWidth = owner->spawnArgs.GetFloat( "sprite_width", "0" );
		const float explicitHeight = owner->spawnArgs.GetFloat( "sprite_height", "0" );
		if( explicitWidth > 0.0f && explicitHeight > 0.0f )
		{
			width = explicitWidth;
			height = explicitHeight;
		}
		else if( explicitWidth > 0.0f && width > 0.0f )
		{
			height *= explicitWidth / width;
			width = explicitWidth;
		}
		else if( explicitHeight > 0.0f && height > 0.0f )
		{
			width *= explicitHeight / height;
			height = explicitHeight;
		}
	}

	renderEntity_t* ownerRenderEntity = owner->GetRenderEntity();
	if( ownerRenderEntity == NULL || width <= 0.0001f || height <= 0.0001f )
	{
		return fallbackLocation;
	}

	idVec3 right = ownerRenderEntity->axis[1];
	idVec3 up = ownerRenderEntity->axis[2];
	if( right.Normalize() <= 0.0001f || up.Normalize() <= 0.0001f )
	{
		return fallbackLocation;
	}

	idVec3 localOffset = vec3_zero;
	if( sprite && sprite->GetPhysics() )
	{
		localOffset = sprite->GetPhysics()->GetOrigin();
	}
	else
	{
		owner->spawnArgs.GetVector( "sprite_offset", "0 0 0", localOffset );
	}
	const idVec3 pivotOrigin = ownerRenderEntity->origin + localOffset * ownerRenderEntity->axis;
	const idVec3 relativePoint = point - pivotOrigin;
	const idVec2& pivot = declaration->GetPivot();

	// Project the trace point into the owner-facing sprite plane. Camera-facing
	// sprites use the owner plane as the authoritative gameplay hit plane;
	// per-view billboard projection is a rendering concern.
	const float normalizedX = pivot.x + ( relativePoint * right ) / width;
	const float normalizedY = pivot.y - ( relativePoint * up ) / height;

	idStr zoneName;
	if( !declaration->GetDamageZoneAtPoint( frame, normalizedX, normalizedY, zoneName ) )
	{
		return fallbackLocation;
	}
	return FindDamageZoneHandle( zoneName.c_str() );
}

/*
================
idSpriteAnimationState::GetDamageForLocation
================
*/
int idSpriteAnimationState::GetDamageForLocation( int damage, int location ) const
{
	if( location < 0 || location >= damageZoneScales.Num() )
	{
		return damage;
	}
	return ( int )ceil( damage * damageZoneScales[location] );
}

/*
================
idSpriteAnimationState::GetDamageGroup
================
*/
const char* idSpriteAnimationState::GetDamageGroup( int location ) const
{
	if( location < 0 || location >= damageZoneNames.Num() )
	{
		return "";
	}
	return damageZoneNames[location].c_str();
}

/*
================
idSpriteAnimationState::SetDamageGroupScale
================
*/
void idSpriteAnimationState::SetDamageGroupScale( const char* groupName, float scale )
{
	const int handle = FindDamageZoneHandle( groupName );
	if( handle != INVALID_JOINT )
	{
		damageZoneScales[handle] = scale;
	}
}

/*
================
idSpriteAnimationState::SetDamageGroupScaleAll
================
*/
void idSpriteAnimationState::SetDamageGroupScaleAll( float scale )
{
	defaultDamageScale = scale;
	for( int i = 0; i < damageZoneScales.Num(); i++ )
	{
		damageZoneScales[i] = scale;
	}
}

/*
================
idSpriteAnimationState::GetDamageGroupScale
================
*/
float idSpriteAnimationState::GetDamageGroupScale( const char* groupName ) const
{
	if( !groupName || !groupName[0] )
	{
		return defaultDamageScale;
	}

	for( int i = 0; i < damageZoneNames.Num(); i++ )
	{
		if( !damageZoneNames[i].Icmp( groupName ) )
		{
			return damageZoneScales[i];
		}
	}
	return owner ? owner->spawnArgs.GetFloat(
		va( "damage_scale %s", groupName ), va( "%f", defaultDamageScale ) ) : defaultDamageScale;
}

/*
================
idSpriteAnimationState::SetAnimationMapping
================
*/
void idSpriteAnimationState::SetAnimationMapping( const char* animationName, const char* spriteDeclName )
{
	AddMapping( animationMappings, animationName, spriteDeclName );
	RegisterDamageZonesForDeclaration( spriteDeclName );
}

void idSpriteAnimationState::ClearMappings()
{
	animationMappings.Clear();
	stateMappings.Clear();
	Reset();
}

void idSpriteAnimationState::SetStateMapping( const char* stateName, const char* spriteDeclName )
{
	AddMapping( stateMappings, stateName, spriteDeclName );
	RegisterDamageZonesForDeclaration( spriteDeclName );
}

void idSpriteAnimationState::Save( idSaveGame* savefile ) const
{
	savefile->WriteObject( owner );
	savefile->WriteObject( thread );
	savefile->WriteString( stateName );
	savefile->WriteString( animationName );
	savefile->WriteString( defaultSpriteDecl );
	savefile->WriteInt( animBlendFrames );
	savefile->WriteInt( lastAnimBlendFrames );
	savefile->WriteBool( disabled );
	savefile->WriteBool( idleAnim );
	savefile->WriteBool( cycle );

	savefile->WriteInt( animationMappings.Num() );
	for( int i = 0; i < animationMappings.Num(); i++ )
	{
		savefile->WriteString( animationMappings[i].name );
		savefile->WriteString( animationMappings[i].spriteDecl );
	}

	savefile->WriteInt( stateMappings.Num() );
	for( int i = 0; i < stateMappings.Num(); i++ )
	{
		savefile->WriteString( stateMappings[i].name );
		savefile->WriteString( stateMappings[i].spriteDecl );
	}

	savefile->WriteInt( jointNames.Num() );
	for( int i = 0; i < jointNames.Num(); i++ )
	{
		savefile->WriteString( jointNames[i] );
	}

	savefile->WriteInt( damageZoneNames.Num() );
	for( int i = 0; i < damageZoneNames.Num(); i++ )
	{
		savefile->WriteString( damageZoneNames[i] );
		savefile->WriteFloat( damageZoneScales[i] );
	}
	savefile->WriteFloat( defaultDamageScale );
}

void idSpriteAnimationState::Restore( idRestoreGame* savefile )
{
	savefile->ReadObject( reinterpret_cast<idClass*&>( owner ) );
	savefile->ReadObject( reinterpret_cast<idClass*&>( thread ) );
	savefile->ReadString( stateName );
	savefile->ReadString( animationName );
	savefile->ReadString( defaultSpriteDecl );
	savefile->ReadInt( animBlendFrames );
	savefile->ReadInt( lastAnimBlendFrames );
	savefile->ReadBool( disabled );
	savefile->ReadBool( idleAnim );
	savefile->ReadBool( cycle );

	int count;
	savefile->ReadInt( count );
	animationMappings.Clear();
	for( int i = 0; i < count; i++ )
	{
		spriteAnimationMapping_t mapping;
		savefile->ReadString( mapping.name );
		savefile->ReadString( mapping.spriteDecl );
		animationMappings.Append( mapping );
	}

	savefile->ReadInt( count );
	stateMappings.Clear();
	for( int i = 0; i < count; i++ )
	{
		spriteAnimationMapping_t mapping;
		savefile->ReadString( mapping.name );
		savefile->ReadString( mapping.spriteDecl );
		stateMappings.Append( mapping );
	}

	jointNames.Clear();
	savefile->ReadInt( count );
	for( int i = 0; i < count; i++ )
	{
		idStr jointName;
		savefile->ReadString( jointName );
		jointNames.Append( jointName );
	}

	damageZoneNames.Clear();
	damageZoneScales.Clear();
	savefile->ReadInt( count );
	for( int i = 0; i < count; i++ )
	{
		idStr zoneName;
		float scale;
		savefile->ReadString( zoneName );
		savefile->ReadFloat( scale );
		damageZoneNames.Append( zoneName );
		damageZoneScales.Append( scale );
	}
	savefile->ReadFloat( defaultDamageScale );
}


/*
===============================================================================

Sprite gameplay visual helpers

===============================================================================
*/

static bool InitSpriteBodyVisual( idActor* actor, idSpriteVisual& visual, idSpriteAnimationState& animationState )
{
	if( !visual.Init( actor, actor->spawnArgs, "sprite", "sprite", actor->fl.networkSync ) )
	{
		gameLocal.Error( "Sprite actor '%s' requires a valid 'sprite' declaration", actor->GetName() );
		return false;
	}

	visual.SuppressOwnerModel();
	if( actor->GetHeadEntity() )
	{
		idSpriteVisual::SuppressEntityModel( actor->GetHeadEntity() );
		actor->GetHeadEntity()->Hide();
	}
	visual.SetHidden( actor->IsHidden() );
	visual.SyncRenderFlags();
	if( visual.GetEntity() )
	{
		visual.GetEntity()->SetSkin( actor->GetSkin() );
	}

	animationState.RefreshVisual();
	return true;
}

static void SyncSpriteBodyVisual( idActor* actor, idSpriteVisual& visual )
{
	if( visual.IsConfigured() )
	{
		visual.SuppressOwnerModel();
	}
	visual.SyncRenderFlags();
	if( visual.GetEntity() )
	{
		visual.GetEntity()->SetSkin( actor->GetSkin() );
		visual.SetHidden( actor->IsHidden() );
	}
	if( actor->GetHeadEntity() )
	{
		actor->GetHeadEntity()->Hide();
	}
}


/*
===============================================================================

idSpriteActor

===============================================================================
*/

CLASS_DECLARATION( idActor, idSpriteActor )
EVENT( EV_Sprite_GetBillboard, idSpriteActor::Event_GetBillboardSprite )
EVENT( EV_Sprite_ClearBillboard, idSpriteActor::Event_ClearBillboardSprite )
EVENT( EV_Sprite_SetAnimationMapping, idSpriteActor::Event_SetBillboardSpriteAnimationMapping )
EVENT( EV_Sprite_SetStateMapping, idSpriteActor::Event_SetBillboardSpriteStateMapping )
EVENT( EV_Sprite_ClearAnimationMappings, idSpriteActor::Event_ClearBillboardSpriteAnimationMappings )
END_CLASS

idSpriteActor::idSpriteActor() : spriteVisual( this )
{
}

idSpriteActor::~idSpriteActor()
{
	spriteAnimationState.Shutdown();
}

void idSpriteActor::Spawn()
{
	spriteAnimationState.Init( this, &spriteVisual, spawnArgs );
	idActor::Spawn();
	InitSpriteVisual();
}

void idSpriteActor::InitSpriteVisual()
{
	InitSpriteBodyVisual( this, spriteVisual, spriteAnimationState );
}

void idSpriteActor::SyncSpriteVisual()
{
	SyncSpriteBodyVisual( this, spriteVisual );
}

void idSpriteActor::Save( idSaveGame* savefile ) const
{
	idActor::Save( savefile );
	spriteVisual.Save( savefile );
	spriteAnimationState.Save( savefile );
}

void idSpriteActor::Restore( idRestoreGame* savefile )
{
	idActor::Restore( savefile );
	spriteVisual.SetOwner( this );
	spriteVisual.Restore( savefile );
	spriteAnimationState.Restore( savefile );
	spriteAnimationState.SetVisual( this, &spriteVisual );
	SyncSpriteVisual();
}

void idSpriteActor::Hide()
{
	idActor::Hide();
	spriteVisual.SetHidden( true );
}

void idSpriteActor::Show()
{
	idActor::Show();
	SyncSpriteVisual();
}

void idSpriteActor::SetModel( const char* modelname )
{
	idActor::SetModel( modelname );
	if( spriteVisual.IsConfigured() )
	{
		spriteVisual.CaptureOwnerModel();
		spriteVisual.SuppressOwnerModel();
	}
}

void idSpriteActor::SetSkin( const idDeclSkin* skin )
{
	idEntity::SetSkin( skin );
	if( spriteVisual.GetEntity() )
	{
		spriteVisual.GetEntity()->SetSkin( skin );
	}
}

void idSpriteActor::SetShaderParm( int parmnum, float value )
{
	idEntity::SetShaderParm( parmnum, value );
	if( spriteVisual.GetEntity() )
	{
		spriteVisual.GetEntity()->SetShaderParm( parmnum, value );
	}
}

void idSpriteActor::SetColor( float red, float green, float blue )
{
	idEntity::SetColor( red, green, blue );
	SyncSpriteVisual();
}

void idSpriteActor::SetColor( const idVec3& color )
{
	idEntity::SetColor( color );
	SyncSpriteVisual();
}

void idSpriteActor::SetColor( const idVec4& color )
{
	idEntity::SetColor( color );
	SyncSpriteVisual();
}

void idSpriteActor::Present()
{
	idActor::Present();
	SyncSpriteVisual();
}

void idSpriteActor::ClearBillboardSprite()
{
	spriteAnimationState.Reset();
	spriteVisual.Clear();
}

void idSpriteActor::SetBillboardSpriteAnimationMapping( const char* animationName, const char* spriteDeclName )
{
	spriteAnimationState.SetAnimationMapping( animationName, spriteDeclName );
	spriteAnimationState.RefreshVisual();
}

void idSpriteActor::SetBillboardSpriteStateMapping( const char* stateName, const char* spriteDeclName )
{
	spriteAnimationState.SetStateMapping( stateName, spriteDeclName );
	spriteAnimationState.RefreshVisual();
}

void idSpriteActor::ClearBillboardSpriteAnimationMappings()
{
	spriteAnimationState.ClearMappings();
}

void idSpriteActor::Event_GetBillboardSprite()
{
	idThread::ReturnEntity( spriteVisual.GetEntity() );
}

void idSpriteActor::Event_ClearBillboardSprite()
{
	ClearBillboardSprite();
}

void idSpriteActor::Event_SetBillboardSpriteAnimationMapping( const char* animationName, const char* spriteDeclName )
{
	SetBillboardSpriteAnimationMapping( animationName, spriteDeclName );
}

void idSpriteActor::Event_SetBillboardSpriteStateMapping( const char* stateName, const char* spriteDeclName )
{
	SetBillboardSpriteStateMapping( stateName, spriteDeclName );
}

void idSpriteActor::Event_ClearBillboardSpriteAnimationMappings()
{
	ClearBillboardSpriteAnimationMappings();
}

idActorAnimationState* idSpriteActor::GetAnimationStateAdapter()
{
	return &spriteAnimationState;
}

bool idSpriteActor::UsesSkeletalAnimationChannels() const
{
	return false;
}


/*
===============================================================================

idSpriteAI

===============================================================================
*/

CLASS_DECLARATION( idAI, idSpriteAI )
EVENT( EV_Sprite_GetBillboard, idSpriteAI::Event_GetBillboardSprite )
EVENT( EV_Sprite_ClearBillboard, idSpriteAI::Event_ClearBillboardSprite )
EVENT( EV_Sprite_SetAnimationMapping, idSpriteAI::Event_SetBillboardSpriteAnimationMapping )
EVENT( EV_Sprite_SetStateMapping, idSpriteAI::Event_SetBillboardSpriteStateMapping )
EVENT( EV_Sprite_ClearAnimationMappings, idSpriteAI::Event_ClearBillboardSpriteAnimationMappings )
END_CLASS

idSpriteAI::idSpriteAI() : spriteVisual( this )
{
}

idSpriteAI::~idSpriteAI()
{
	spriteAnimationState.Shutdown();
}

bool idSpriteAI::UsesSkeletalAnimationChannels() const
{
	return false;
}

void idSpriteAI::Spawn()
{
	spriteAnimationState.Init( this, &spriteVisual, spawnArgs );
	idAI::Spawn();
	InitSpriteVisual();
}

void idSpriteAI::InitSpriteVisual()
{
	InitSpriteBodyVisual( this, spriteVisual, spriteAnimationState );
}

void idSpriteAI::SyncSpriteVisual()
{
	SyncSpriteBodyVisual( this, spriteVisual );
}

void idSpriteAI::Save( idSaveGame* savefile ) const
{
	idAI::Save( savefile );
	spriteVisual.Save( savefile );
	spriteAnimationState.Save( savefile );
}

void idSpriteAI::Restore( idRestoreGame* savefile )
{
	idAI::Restore( savefile );
	spriteVisual.SetOwner( this );
	spriteVisual.Restore( savefile );
	spriteAnimationState.Restore( savefile );
	spriteAnimationState.SetVisual( this, &spriteVisual );
	SyncSpriteVisual();
}

void idSpriteAI::Hide()
{
	idAI::Hide();
	spriteVisual.SetHidden( true );
}

void idSpriteAI::Show()
{
	idAI::Show();
	SyncSpriteVisual();
}

void idSpriteAI::SetModel( const char* modelname )
{
	idAI::SetModel( modelname );
	if( spriteVisual.IsConfigured() )
	{
		spriteVisual.CaptureOwnerModel();
		spriteVisual.SuppressOwnerModel();
	}
}

void idSpriteAI::SetSkin( const idDeclSkin* skin )
{
	idEntity::SetSkin( skin );
	if( spriteVisual.GetEntity() )
	{
		spriteVisual.GetEntity()->SetSkin( skin );
	}
}

void idSpriteAI::SetShaderParm( int parmnum, float value )
{
	idEntity::SetShaderParm( parmnum, value );
	if( spriteVisual.GetEntity() )
	{
		spriteVisual.GetEntity()->SetShaderParm( parmnum, value );
	}
}

void idSpriteAI::SetColor( float red, float green, float blue )
{
	idEntity::SetColor( red, green, blue );
	SyncSpriteVisual();
}

void idSpriteAI::SetColor( const idVec3& color )
{
	idEntity::SetColor( color );
	SyncSpriteVisual();
}

void idSpriteAI::SetColor( const idVec4& color )
{
	idEntity::SetColor( color );
	SyncSpriteVisual();
}

void idSpriteAI::Present()
{
	idAI::Present();
	SyncSpriteVisual();
}

void idSpriteAI::ClearBillboardSprite()
{
	spriteAnimationState.Reset();
	spriteVisual.Clear();
}

void idSpriteAI::SetBillboardSpriteAnimationMapping( const char* animationName, const char* spriteDeclName )
{
	spriteAnimationState.SetAnimationMapping( animationName, spriteDeclName );
	spriteAnimationState.RefreshVisual();
}

void idSpriteAI::SetBillboardSpriteStateMapping( const char* stateName, const char* spriteDeclName )
{
	spriteAnimationState.SetStateMapping( stateName, spriteDeclName );
	spriteAnimationState.RefreshVisual();
}

void idSpriteAI::ClearBillboardSpriteAnimationMappings()
{
	spriteAnimationState.ClearMappings();
}

void idSpriteAI::Event_GetBillboardSprite()
{
	idThread::ReturnEntity( spriteVisual.GetEntity() );
}

void idSpriteAI::Event_ClearBillboardSprite()
{
	ClearBillboardSprite();
}

void idSpriteAI::Event_SetBillboardSpriteAnimationMapping( const char* animationName, const char* spriteDeclName )
{
	SetBillboardSpriteAnimationMapping( animationName, spriteDeclName );
}

void idSpriteAI::Event_SetBillboardSpriteStateMapping( const char* stateName, const char* spriteDeclName )
{
	SetBillboardSpriteStateMapping( stateName, spriteDeclName );
}

void idSpriteAI::Event_ClearBillboardSpriteAnimationMappings()
{
	ClearBillboardSpriteAnimationMappings();
}

idActorAnimationState* idSpriteAI::GetAnimationStateAdapter()
{
	return &spriteAnimationState;
}



/*
===============================================================================

idSpritePlayer

===============================================================================
*/

CLASS_DECLARATION( idPlayer, idSpritePlayer )
EVENT( EV_Sprite_GetBillboard, idSpritePlayer::Event_GetBillboardSprite )
EVENT( EV_Sprite_ClearBillboard, idSpritePlayer::Event_ClearBillboardSprite )
EVENT( EV_Sprite_SetAnimationMapping, idSpritePlayer::Event_SetBillboardSpriteAnimationMapping )
EVENT( EV_Sprite_SetStateMapping, idSpritePlayer::Event_SetBillboardSpriteStateMapping )
EVENT( EV_Sprite_ClearAnimationMappings, idSpritePlayer::Event_ClearBillboardSpriteAnimationMappings )
END_CLASS

idSpritePlayer::idSpritePlayer() : spriteVisual( this )
{
}

idSpritePlayer::~idSpritePlayer()
{
	spriteAnimationState.Shutdown();
}

bool idSpritePlayer::UsesSkeletalAnimationChannels() const
{
	return false;
}

void idSpritePlayer::Spawn()
{
	spriteAnimationState.Init( this, &spriteVisual, spawnArgs );
	idPlayer::Spawn();
	InitSpriteVisual();
}

void idSpritePlayer::InitSpriteVisual()
{
	InitSpriteBodyVisual( this, spriteVisual, spriteAnimationState );
}

void idSpritePlayer::SyncSpriteVisual()
{
	SyncSpriteBodyVisual( this, spriteVisual );
}

void idSpritePlayer::Save( idSaveGame* savefile ) const
{
	idPlayer::Save( savefile );
	spriteVisual.Save( savefile );
	spriteAnimationState.Save( savefile );
}

void idSpritePlayer::Restore( idRestoreGame* savefile )
{
	idPlayer::Restore( savefile );
	spriteVisual.SetOwner( this );
	spriteVisual.Restore( savefile );
	spriteAnimationState.Restore( savefile );
	spriteAnimationState.SetVisual( this, &spriteVisual );
	SyncSpriteVisual();
}

void idSpritePlayer::Hide()
{
	idPlayer::Hide();
	spriteVisual.SetHidden( true );
}

void idSpritePlayer::Show()
{
	idPlayer::Show();
	SyncSpriteVisual();
}

void idSpritePlayer::SetModel( const char* modelname )
{
	idPlayer::SetModel( modelname );
	if( spriteVisual.IsConfigured() )
	{
		spriteVisual.CaptureOwnerModel();
		spriteVisual.SuppressOwnerModel();
	}
}

void idSpritePlayer::SetSkin( const idDeclSkin* skin )
{
	idEntity::SetSkin( skin );
	if( spriteVisual.GetEntity() )
	{
		spriteVisual.GetEntity()->SetSkin( skin );
	}
}

void idSpritePlayer::SetShaderParm( int parmnum, float value )
{
	idEntity::SetShaderParm( parmnum, value );
	if( spriteVisual.GetEntity() )
	{
		spriteVisual.GetEntity()->SetShaderParm( parmnum, value );
	}
}

void idSpritePlayer::SetColor( float red, float green, float blue )
{
	idEntity::SetColor( red, green, blue );
	SyncSpriteVisual();
}

void idSpritePlayer::SetColor( const idVec3& color )
{
	idEntity::SetColor( color );
	SyncSpriteVisual();
}

void idSpritePlayer::SetColor( const idVec4& color )
{
	idEntity::SetColor( color );
	SyncSpriteVisual();
}

void idSpritePlayer::Present()
{
	idPlayer::Present();
	SyncSpriteVisual();
}

void idSpritePlayer::ClearBillboardSprite()
{
	spriteAnimationState.Reset();
	spriteVisual.Clear();
}

void idSpritePlayer::SetBillboardSpriteAnimationMapping( const char* animationName, const char* spriteDeclName )
{
	spriteAnimationState.SetAnimationMapping( animationName, spriteDeclName );
	spriteAnimationState.RefreshVisual();
}

void idSpritePlayer::SetBillboardSpriteStateMapping( const char* stateName, const char* spriteDeclName )
{
	spriteAnimationState.SetStateMapping( stateName, spriteDeclName );
	spriteAnimationState.RefreshVisual();
}

void idSpritePlayer::ClearBillboardSpriteAnimationMappings()
{
	spriteAnimationState.ClearMappings();
}

void idSpritePlayer::Event_GetBillboardSprite()
{
	idThread::ReturnEntity( spriteVisual.GetEntity() );
}

void idSpritePlayer::Event_ClearBillboardSprite()
{
	ClearBillboardSprite();
}

void idSpritePlayer::Event_SetBillboardSpriteAnimationMapping( const char* animationName, const char* spriteDeclName )
{
	SetBillboardSpriteAnimationMapping( animationName, spriteDeclName );
}

void idSpritePlayer::Event_SetBillboardSpriteStateMapping( const char* stateName, const char* spriteDeclName )
{
	SetBillboardSpriteStateMapping( stateName, spriteDeclName );
}

void idSpritePlayer::Event_ClearBillboardSpriteAnimationMappings()
{
	ClearBillboardSpriteAnimationMappings();
}

idActorAnimationState* idSpritePlayer::GetAnimationStateAdapter()
{
	return &spriteAnimationState;
}



/*
===============================================================================

idSpriteWeapon

===============================================================================
*/

CLASS_DECLARATION( idWeapon, idSpriteWeapon )
EVENT( EV_Sprite_GetView, idSpriteWeapon::Event_GetViewSpriteEntity )
EVENT( EV_Sprite_GetWorld, idSpriteWeapon::Event_GetWorldSpriteEntity )
EVENT( EV_Sprite_ClearView, idSpriteWeapon::Event_ClearViewSprite )
EVENT( EV_Sprite_ClearWorld, idSpriteWeapon::Event_ClearWorldSprite )
END_CLASS

idSpriteWeapon::idSpriteWeapon() : viewSpriteVisual( this )
{
}

idSpriteWeapon::~idSpriteWeapon()
{
}

void idSpriteWeapon::Spawn()
{
	idWeapon::Spawn();
	worldSpriteVisual.SetOwner( GetWorldModel() );
}

void idSpriteWeapon::ClearViewSprite()
{
	viewSpriteVisual.Clear();
	viewAnchorNames.Clear();
	barrelJointView = animator.GetJointHandle( "barrel" );
	flashJointView = animator.GetJointHandle( "flash" );
	ejectJointView = animator.GetJointHandle( "eject" );
	guiLightJointView = animator.GetJointHandle( "guiLight" );
	ventLightJointView = animator.GetJointHandle( "ventLight" );
	const idDeclEntityDef* definition = GetDeclEntityDef();
	const char* smokeJoint = definition ? definition->dict.GetString( "smoke_joint", "" ) : "";
	smokeJointView = smokeJoint[0] ? animator.GetJointHandle( smokeJoint ) : INVALID_JOINT;
	RegisterSpriteWeaponAnchors();
}

void idSpriteWeapon::ClearWorldSprite()
{
	worldSpriteVisual.Clear();
	worldAnchorNames.Clear();
	idAnimatedEntity* worldModel = GetWorldModel();
	idAnimator* worldAnimator = worldModel ? worldModel->GetAnimator() : NULL;
	flashJointWorld = worldAnimator ? worldAnimator->GetJointHandle( "flash" ) : INVALID_JOINT;
	barrelJointWorld = worldAnimator ? worldAnimator->GetJointHandle( "muzzle" ) : INVALID_JOINT;
	ejectJointWorld = worldAnimator ? worldAnimator->GetJointHandle( "eject" ) : INVALID_JOINT;
	RegisterSpriteWeaponAnchors();
}

void idSpriteWeapon::Event_GetViewSpriteEntity()
{
	idThread::ReturnEntity( viewSpriteVisual.GetEntity() );
}

void idSpriteWeapon::Event_GetWorldSpriteEntity()
{
	idThread::ReturnEntity( worldSpriteVisual.GetEntity() );
}

void idSpriteWeapon::Event_ClearViewSprite()
{
	ClearViewSprite();
}

void idSpriteWeapon::Event_ClearWorldSprite()
{
	ClearWorldSprite();
}

jointHandle_t idSpriteWeapon::RegisterSpriteWeaponAnchor( idList<idStr>& names, const char* name )
{
	if( !name || !name[0] )
	{
		return INVALID_JOINT;
	}

	for( int i = 0; i < names.Num(); i++ )
	{
		if( !names[i].Icmp( name ) )
		{
			return ( jointHandle_t )i;
		}
	}

	if( names.Num() >= 32767 )
	{
		return INVALID_JOINT;
	}

	names.Append( name );
	return ( jointHandle_t )( names.Num() - 1 );
}

const char* idSpriteWeapon::FindSpriteWeaponAnchor( const idList<idStr>& names, jointHandle_t handle ) const
{
	if( handle < 0 || handle >= names.Num() )
	{
		return NULL;
	}
	return names[handle].c_str();
}

jointHandle_t idSpriteWeapon::GetWeaponJointHandle( bool viewModel, const char* jointName )
{
	const idDeclEntityDef* definition = GetDeclEntityDef();
	if( definition )
	{
		const char* spriteDeclaration = definition->dict.GetString( viewModel ? "sprite_view" : "sprite_world" );
		if( spriteDeclaration && spriteDeclaration[0] )
		{
			return RegisterSpriteWeaponAnchor( viewModel ? viewAnchorNames : worldAnchorNames, jointName );
		}
	}
	return idWeapon::GetWeaponJointHandle( viewModel, jointName );
}

void idSpriteWeapon::RegisterSpriteWeaponAnchors()
{
	const idDeclEntityDef* definition = GetDeclEntityDef();
	if( !definition )
	{
		viewAnchorNames.Clear();
		worldAnchorNames.Clear();
		return;
	}

	// This registry is intentionally rebuilt in a deterministic order. The
	// weapon serializer stores numeric handles in particle/light records, so
	// the same names must receive the same indices after restore.
	viewAnchorNames.Clear();
	worldAnchorNames.Clear();

	if( viewSpriteVisual.IsConfigured() )
	{
		barrelJointView = RegisterSpriteWeaponAnchor( viewAnchorNames, "barrel" );
		flashJointView = RegisterSpriteWeaponAnchor( viewAnchorNames, "flash" );
		ejectJointView = RegisterSpriteWeaponAnchor( viewAnchorNames, "eject" );
		guiLightJointView = RegisterSpriteWeaponAnchor( viewAnchorNames, "guiLight" );
		ventLightJointView = RegisterSpriteWeaponAnchor( viewAnchorNames, "ventLight" );

		const char* smokeJoint = definition->dict.GetString( "smoke_joint", "" );
		smokeJointView = smokeJoint[0] ?
			RegisterSpriteWeaponAnchor( viewAnchorNames, smokeJoint ) : INVALID_JOINT;

		for( int i = 0; i < weaponParticles.Num(); i++ )
		{
			WeaponParticle_t* particle = weaponParticles.GetIndex( i );
			const char* jointName = definition->dict.GetString( va( "%s_joint", particle->name ) );
			particle->joint = RegisterSpriteWeaponAnchor( viewAnchorNames, jointName );
		}

		for( int i = 0; i < weaponLights.Num(); i++ )
		{
			WeaponLight_t* light = weaponLights.GetIndex( i );
			const char* jointName = definition->dict.GetString( va( "%s_joint", light->name ) );
			light->joint = RegisterSpriteWeaponAnchor( viewAnchorNames, jointName );
		}
	}
	else
	{
		barrelJointView = idWeapon::GetWeaponJointHandle( true, "barrel" );
		flashJointView = idWeapon::GetWeaponJointHandle( true, "flash" );
		ejectJointView = idWeapon::GetWeaponJointHandle( true, "eject" );
		guiLightJointView = idWeapon::GetWeaponJointHandle( true, "guiLight" );
		ventLightJointView = idWeapon::GetWeaponJointHandle( true, "ventLight" );
		const char* smokeJoint = definition->dict.GetString( "smoke_joint", "" );
		smokeJointView = smokeJoint[0] ? idWeapon::GetWeaponJointHandle( true, smokeJoint ) : INVALID_JOINT;

		for( int i = 0; i < weaponParticles.Num(); i++ )
		{
			WeaponParticle_t* particle = weaponParticles.GetIndex( i );
			const char* jointName = definition->dict.GetString( va( "%s_joint", particle->name ) );
			particle->joint = idWeapon::GetWeaponJointHandle( true, jointName );
		}

		for( int i = 0; i < weaponLights.Num(); i++ )
		{
			WeaponLight_t* light = weaponLights.GetIndex( i );
			const char* jointName = definition->dict.GetString( va( "%s_joint", light->name ) );
			light->joint = idWeapon::GetWeaponJointHandle( true, jointName );
		}
	}

	if( worldSpriteVisual.IsConfigured() )
	{
		flashJointWorld = RegisterSpriteWeaponAnchor( worldAnchorNames, "flash" );
		barrelJointWorld = RegisterSpriteWeaponAnchor( worldAnchorNames, "muzzle" );
		ejectJointWorld = RegisterSpriteWeaponAnchor( worldAnchorNames, "eject" );
	}
	else
	{
		flashJointWorld = idWeapon::GetWeaponJointHandle( false, "flash" );
		barrelJointWorld = idWeapon::GetWeaponJointHandle( false, "muzzle" );
		ejectJointWorld = idWeapon::GetWeaponJointHandle( false, "eject" );
	}
}

/*
================
idSpriteWeapon::GetSpriteWeaponAnchorTransform
================
*/
bool idSpriteWeapon::GetSpriteWeaponAnchorTransform( bool viewModel, jointHandle_t handle,
	idVec3& origin, idMat3& axis ) const
{
	const idList<idStr>& names = viewModel ? viewAnchorNames : worldAnchorNames;
	const char* anchorName = FindSpriteWeaponAnchor( names, handle );
	if( !anchorName )
	{
		return false;
	}

	const idSpriteVisual& visual = viewModel ? viewSpriteVisual : worldSpriteVisual;
	idSpriteEntity* sprite = visual.GetEntity();
	const idDeclEntityDef* definition = GetDeclEntityDef();
	if( !definition )
	{
		return false;
	}

	const char* declarationName = NULL;
	if( sprite && sprite->GetSprite() )
	{
		declarationName = sprite->GetSprite()->GetName();
	}
	else
	{
		declarationName = definition->dict.GetString( viewModel ? "sprite_view" : "sprite_world" );
	}

	const idDeclSprite* declaration = declarationName && declarationName[0] ?
		static_cast<const idDeclSprite*>( declManager->FindType( DECL_SPRITE, declarationName, false ) ) : NULL;
	if( !declaration || declaration->GetState() != DS_PARSED )
	{
		return false;
	}

	const int frame = sprite ? sprite->GetCurrentFrame() : 0;
	idVec2 anchor;
	if( !declaration->GetAnchorPosition( anchorName, frame, anchor ) )
	{
		return false;
	}

	float width = 16.0f;
	float height = 16.0f;
	if( sprite )
	{
		sprite->GetSpriteWorldSize( width, height );
	}
	else
	{
		const idMaterial* material = declaration->GetMaterial();
		if( material )
		{
			int pixelWidth = 0;
			int pixelHeight = 0;
			if( material->GetSpriteFrameSize( pixelWidth, pixelHeight ) )
			{
				width = ( float )pixelWidth;
				height = ( float )pixelHeight;
			}
			float unitsPerPixel = material->GetSpriteUnitsPerPixel();
			if( unitsPerPixel <= 0.0f )
			{
				unitsPerPixel = 1.0f;
			}
			width *= unitsPerPixel;
			height *= unitsPerPixel;
		}

		const char* widthKey = viewModel ? "sprite_view_width" : "sprite_world_width";
		const char* heightKey = viewModel ? "sprite_view_height" : "sprite_world_height";
		const float explicitWidth = definition->dict.GetFloat( widthKey, "0" );
		const float explicitHeight = definition->dict.GetFloat( heightKey, "0" );
		if( explicitWidth > 0.0f && explicitHeight > 0.0f )
		{
			width = explicitWidth;
			height = explicitHeight;
		}
		else if( explicitWidth > 0.0f && width > 0.0f )
		{
			height *= explicitWidth / width;
			width = explicitWidth;
		}
		else if( explicitHeight > 0.0f && height > 0.0f )
		{
			width *= explicitHeight / height;
			height = explicitHeight;
		}
	}

	idVec3 parentOrigin;
	idMat3 parentAxis;
	if( viewModel )
	{
		parentOrigin = viewWeaponOrigin;
		parentAxis = viewWeaponAxis;
	}
	else
	{
		idAnimatedEntity* worldModel = const_cast<idSpriteWeapon*>( this )->GetWorldModel();
		renderEntity_t* worldRender = worldModel ? worldModel->GetRenderEntity() : NULL;
		if( worldRender == NULL )
		{
			return false;
		}
		parentOrigin = worldRender->origin;
		parentAxis = worldRender->axis;
	}

	idVec3 localOffset = vec3_zero;
	if( sprite && sprite->GetPhysics() )
	{
		localOffset = sprite->GetPhysics()->GetOrigin();
	}
	else
	{
		definition->dict.GetVector( viewModel ? "sprite_view_offset" : "sprite_world_offset", "0 0 0", localOffset );
	}

	origin = parentOrigin + localOffset * parentAxis;

	// The renderer uses the active render view to build camera-facing and
	// upright billboard bases. Weapon gameplay uses the owner's current view
	// as its canonical first-person basis; world-facing anchors use that same
	// view for the horizontal projection while retaining the weapon's world up.
	idMat3 referenceViewAxis = playerViewAxis;
	if( owner == NULL )
	{
		referenceViewAxis = parentAxis;
	}

	const spriteDeclFacingMode_t facing = sprite ? sprite->GetFacingMode() : declaration->GetFacingMode();
	idVec3 right;
	idVec3 up;
	if( facing == SPRITE_DECL_FACING_CAMERA )
	{
		right = referenceViewAxis[1];
		up = referenceViewAxis[2];
	}
	else
	{
		up = parentAxis[2];
		if( up.Normalize() <= 0.0001f )
		{
			up.Set( 0.0f, 0.0f, 1.0f );
		}
		right = referenceViewAxis[1] - up * ( referenceViewAxis[1] * up );
		if( right.Normalize() <= 0.0001f )
		{
			right = parentAxis[1] - up * ( parentAxis[1] * up );
		}
		if( right.Normalize() <= 0.0001f )
		{
			right = up.Cross( parentAxis[0] );
		}
		if( right.Normalize() <= 0.0001f )
		{
			right.Set( 1.0f, 0.0f, 0.0f );
		}
	}

	if( right.Normalize() <= 0.0001f || up.Normalize() <= 0.0001f )
	{
		return false;
	}

	const idVec2& pivot = declaration->GetPivot();
	origin += right * ( ( anchor.x - pivot.x ) * width );
	origin += up * ( ( pivot.y - anchor.y ) * height );

	axis[1] = right;
	axis[2] = up;
	axis[0] = right.Cross( up );
	if( axis[0].Normalize() <= 0.0001f )
	{
		axis = parentAxis;
	}
	return true;
}

/*
================
idSpriteWeapon::GetGlobalJointTransform
================
*/
bool idSpriteWeapon::GetGlobalJointTransform( bool viewModel, const jointHandle_t jointHandle,
	idVec3& offset, idMat3& axis )
{
	if( FindSpriteWeaponAnchor( viewModel ? viewAnchorNames : worldAnchorNames, jointHandle ) )
	{
		if( GetSpriteWeaponAnchorTransform( viewModel, jointHandle, offset, axis ) )
		{
			return true;
		}

		offset = viewModel ? viewWeaponOrigin : ( GetWorldModel() ? GetWorldModel()->GetPhysics()->GetOrigin() : vec3_origin );
		axis = viewModel ? viewWeaponAxis : ( GetWorldModel() ? GetWorldModel()->GetPhysics()->GetAxis() : mat3_identity );
		return false;
	}

	return idWeapon::GetGlobalJointTransform( viewModel, jointHandle, offset, axis );
}

void idSpriteWeapon::ConfigureSpriteVisuals()
{
	const idDeclEntityDef* definition = GetDeclEntityDef();
	if( !definition )
	{
		return;
	}

	viewSpriteVisual.Init( this, definition->dict, "sprite_view", "sprite_view", fl.networkSync );

	idAnimatedEntity* worldModel = GetWorldModel();
	if( worldModel )
	{
		worldSpriteVisual.SetOwner( worldModel );
		if( worldSpriteVisual.Init( worldModel, definition->dict, "sprite_world", "sprite_world", worldModel->fl.networkSync ) && worldSpriteVisual.IsConfigured() )
		{
			worldSpriteVisual.SuppressOwnerModel();
			worldSpriteVisual.SetHidden( worldModel->IsHidden() );
			worldSpriteVisual.SyncRenderFlags();
		}
	}

	if( viewSpriteVisual.IsConfigured() )
	{
		viewSpriteVisual.SuppressOwnerModel();
		viewSpriteVisual.SyncRenderFlags();
	}

	RegisterSpriteWeaponAnchors();
}

void idSpriteWeapon::SyncSpriteVisuals()
{
	if( viewSpriteVisual.IsConfigured() )
	{
		viewSpriteVisual.SuppressOwnerModel();
	}
	viewSpriteVisual.SyncRenderFlags();
	if( viewSpriteVisual.GetEntity() )
	{
		viewSpriteVisual.GetEntity()->SetSkin( GetSkin() );
	}
	if( GetWorldModel() )
	{
		worldSpriteVisual.SetOwner( GetWorldModel() );
		worldSpriteVisual.SyncRenderFlags();
		if( worldSpriteVisual.GetEntity() )
		{
			worldSpriteVisual.GetEntity()->SetSkin( GetWorldModel()->GetSkin() );
			worldSpriteVisual.SuppressOwnerModel();
		}
	}
}

bool idSpriteWeapon::RequiresWorldModelAnchor() const
{
	const idDeclEntityDef* definition = GetDeclEntityDef();
	if( !definition || !definition->dict.GetString( "sprite_world" )[0] )
	{
		return false;
	}
	if( !definition->dict.GetString( "joint_attach" )[0] )
	{
		gameLocal.Error( "Sprite weapon '%s' uses sprite_world but is missing joint_attach", GetName() );
	}
	return true;
}

void idSpriteWeapon::SetState( const char* stateName, int blendFrames )
{
	idWeapon::SetState( stateName, blendFrames );
	ApplySpriteState( stateName );
}

void idSpriteWeapon::ApplySpriteState( const char* stateName )
{
	const idDeclEntityDef* definition = GetDeclEntityDef();
	if( !definition || !stateName || !stateName[0] )
	{
		return;
	}

	idStr key = va( "sprite_view_state_%s", stateName );
	const char* declaration = definition->dict.GetString( key );
	if( !declaration[0] )
	{
		key = va( "sprite_view_anim_%s", stateName );
		declaration = definition->dict.GetString( key );
	}
	if( declaration[0] && viewSpriteVisual.GetEntity() )
	{
		idSpriteEntity* sprite = viewSpriteVisual.GetEntity();
		if( sprite->SetSprite( declaration ) )
		{
			sprite->Play( true );
		}
	}

	key = va( "sprite_world_state_%s", stateName );
	declaration = definition->dict.GetString( key );
	if( !declaration[0] )
	{
		key = va( "sprite_world_anim_%s", stateName );
		declaration = definition->dict.GetString( key );
	}
	if( declaration[0] && worldSpriteVisual.GetEntity() )
	{
		idSpriteEntity* sprite = worldSpriteVisual.GetEntity();
		if( sprite->SetSprite( declaration ) )
		{
			sprite->Play( true );
		}
	}
}

void idSpriteWeapon::GetWeaponDef( const char* objectname, int ammoinclip )
{
	viewSpriteVisual.Clear();
	worldSpriteVisual.Clear();
	viewAnchorNames.Clear();
	worldAnchorNames.Clear();
	idWeapon::GetWeaponDef( objectname, ammoinclip );
	ConfigureSpriteVisuals();
	RegisterSpriteWeaponAnchors();
	if( state.Length() )
	{
		ApplySpriteState( state.c_str() );
	}
}

void idSpriteWeapon::SetModel( const char* modelname )
{
	idWeapon::SetModel( modelname );
	if( viewSpriteVisual.IsConfigured() )
	{
		viewSpriteVisual.CaptureOwnerModel();
		viewSpriteVisual.SuppressOwnerModel();
	}
}

void idSpriteWeapon::SetSkin( const idDeclSkin* skin )
{
	idWeapon::SetSkin( skin );
	SyncSpriteVisuals();
}

void idSpriteWeapon::SetShaderParm( int parmnum, float value )
{
	idEntity::SetShaderParm( parmnum, value );
	if( viewSpriteVisual.GetEntity() )
	{
		viewSpriteVisual.GetEntity()->SetShaderParm( parmnum, value );
	}
	SyncSpriteVisuals();
}

void idSpriteWeapon::SetColor( float red, float green, float blue )
{
	idEntity::SetColor( red, green, blue );
	SyncSpriteVisuals();
}

void idSpriteWeapon::SetColor( const idVec3& color )
{
	idEntity::SetColor( color );
	SyncSpriteVisuals();
}

void idSpriteWeapon::SetColor( const idVec4& color )
{
	idEntity::SetColor( color );
	SyncSpriteVisuals();
}

void idSpriteWeapon::HideWeapon()
{
	idWeapon::HideWeapon();
	viewSpriteVisual.SetHidden( true );
	worldSpriteVisual.SetHidden( true );
}

void idSpriteWeapon::ShowWeapon()
{
	idWeapon::ShowWeapon();
	viewSpriteVisual.SetHidden( false );
	worldSpriteVisual.SetHidden( false );
}

void idSpriteWeapon::HideWorldModel()
{
	idWeapon::HideWorldModel();
	worldSpriteVisual.SetHidden( true );
}

void idSpriteWeapon::ShowWorldModel()
{
	idWeapon::ShowWorldModel();
	worldSpriteVisual.SetHidden( false );
}

void idSpriteWeapon::PresentWeapon( bool showViewModel )
{
	ConfigureSpriteVisuals();
	idWeapon::PresentWeapon( showViewModel );
	SyncSpriteVisuals();
}

void idSpriteWeapon::Save( idSaveGame* savefile ) const
{
	idWeapon::Save( savefile );
	viewSpriteVisual.Save( savefile );
	worldSpriteVisual.Save( savefile );
}

void idSpriteWeapon::Restore( idRestoreGame* savefile )
{
	idWeapon::Restore( savefile );
	viewSpriteVisual.SetOwner( this );
	viewSpriteVisual.Restore( savefile );
	worldSpriteVisual.SetOwner( GetWorldModel() );
	worldSpriteVisual.Restore( savefile );
	RegisterSpriteWeaponAnchors();
	SyncSpriteVisuals();
}


/*
===============================================================================

idSpriteItem

===============================================================================
*/

CLASS_DECLARATION( idItem, idSpriteItem )
EVENT( EV_Sprite_GetBillboard, idSpriteItem::Event_GetBillboardSprite )
EVENT( EV_Sprite_ClearBillboard, idSpriteItem::Event_ClearBillboardSprite )
END_CLASS

idSpriteItem::idSpriteItem() : spriteVisual( this )
{
}

idSpriteItem::~idSpriteItem()
{
}

void idSpriteItem::Spawn()
{
	idItem::Spawn();
	InitSpriteVisual();
}

void idSpriteItem::ClearBillboardSprite()
{
	spriteVisual.Clear();
}

void idSpriteItem::Event_GetBillboardSprite()
{
	idThread::ReturnEntity( spriteVisual.GetEntity() );
}

void idSpriteItem::Event_ClearBillboardSprite()
{
	ClearBillboardSprite();
}

void idSpriteItem::InitSpriteVisual()
{
	if( !spriteVisual.Init( this, spawnArgs, "sprite", "sprite", fl.networkSync ) )
	{
		gameLocal.Error( "Sprite item '%s' requires a valid 'sprite' declaration", GetName() );
		return;
	}

	spriteVisual.SuppressOwnerModel();
	spriteVisual.SetHidden( IsHidden() );
	spriteVisual.SyncRenderFlags();
	if( spriteVisual.GetEntity() )
	{
		spriteVisual.GetEntity()->SetSkin( GetSkin() );
	}
}

void idSpriteItem::SyncSpriteVisual()
{
	if( spriteVisual.IsConfigured() )
	{
		spriteVisual.SuppressOwnerModel();
	}
	spriteVisual.SyncRenderFlags();
	if( spriteVisual.GetEntity() )
	{
		spriteVisual.GetEntity()->SetSkin( GetSkin() );
		spriteVisual.SetHidden( IsHidden() );
	}
}

void idSpriteItem::Save( idSaveGame* savefile ) const
{
	idItem::Save( savefile );
	spriteVisual.Save( savefile );
}

void idSpriteItem::Restore( idRestoreGame* savefile )
{
	idItem::Restore( savefile );
	spriteVisual.SetOwner( this );
	spriteVisual.Restore( savefile );
	SyncSpriteVisual();
}

void idSpriteItem::Hide()
{
	idItem::Hide();
	spriteVisual.SetHidden( true );
}

void idSpriteItem::Show()
{
	idItem::Show();
	SyncSpriteVisual();
}

void idSpriteItem::SetModel( const char* modelname )
{
	idEntity::SetModel( modelname );
	if( spriteVisual.IsConfigured() )
	{
		spriteVisual.CaptureOwnerModel();
		spriteVisual.SuppressOwnerModel();
	}
}

void idSpriteItem::SetSkin( const idDeclSkin* skin )
{
	idEntity::SetSkin( skin );
	if( spriteVisual.GetEntity() )
	{
		spriteVisual.GetEntity()->SetSkin( skin );
	}
}

void idSpriteItem::SetShaderParm( int parmnum, float value )
{
	idEntity::SetShaderParm( parmnum, value );
	if( spriteVisual.GetEntity() )
	{
		spriteVisual.GetEntity()->SetShaderParm( parmnum, value );
	}
}

void idSpriteItem::SetColor( float red, float green, float blue )
{
	idEntity::SetColor( red, green, blue );
	SyncSpriteVisual();
}

void idSpriteItem::SetColor( const idVec3& color )
{
	idEntity::SetColor( color );
	SyncSpriteVisual();
}

void idSpriteItem::SetColor( const idVec4& color )
{
	idEntity::SetColor( color );
	SyncSpriteVisual();
}

void idSpriteItem::Present()
{
	idItem::Present();
	SyncSpriteVisual();
}
