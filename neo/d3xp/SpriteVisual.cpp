/*
===========================================================================

Doom 3 BFG Edition GPL Source Code
Copyright (C) 1993-2012 id Software LLC, a ZeniMax Media company.
Copyright (C) 2026 Justin Marshall.

This file is part of the Doom 3 BFG Edition GPL Source Code ("Doom 3 BFG Edition Source Code").

Doom 3 BFG Edition Source Code is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by the Free Software
Foundation, either version 3 of the License, or (at your option) any later version.

===========================================================================
*/

#include "precompiled.h"
#pragma hdrstop

#include "Game_local.h"
#include "SpriteVisual.h"
#include "SpriteEntity.h"

idSpriteVisual::idSpriteVisual( idEntity* parent )
{
	owner = parent;
	spriteSpawnId = 0;
	configured = false;
	ownsEntity = false;
	baseModel = NULL;
}

idSpriteVisual::~idSpriteVisual()
{
	Clear();
}

void idSpriteVisual::SetOwner( idEntity* parent )
{
	owner = parent;
}

idSpriteEntity* idSpriteVisual::GetEntity() const
{
	if( spriteSpawnId != 0 )
	{
		idEntityPtr<idSpriteEntity> spritePtr;
		spritePtr.SetSpawnId( spriteSpawnId );
		idSpriteEntity* sprite = spritePtr.GetEntity();
		if( sprite && ( !owner || sprite->GetBindMaster() == owner ) )
		{
			return sprite;
		}
	}

	if( !owner )
	{
		return NULL;
	}

	for( idEntity* ent = owner->GetNextTeamEntity(); ent != NULL; ent = ent->GetNextTeamEntity() )
	{
		if( ent->GetBindMaster() == owner && ent->IsType( idSpriteEntity::Type ) &&
			( !spriteEntityName.Length() || idStr::Icmp( ent->GetName(), spriteEntityName.c_str() ) == 0 ) )
		{
			return static_cast<idSpriteEntity*>( ent );
		}
	}

	return NULL;
}

bool idSpriteVisual::Init( idEntity* parent, const idDict& sourceArgs, const char* declKey,
	const char* prefix, bool networkSync )
{
	if( !parent || !declKey || !prefix )
	{
		return false;
	}

	idStr declName = sourceArgs.GetString( declKey, "" );
	if( !declName.Length() )
	{
		return false;
	}

	if( configured && owner == parent && spriteDeclName.Icmp( declName ) == 0 )
	{
		if( GetEntity() || ( networkSync && common->IsClient() && !common->IsServer() ) )
		{
			return true;
		}
	}

	// Reuse a child created by the server or restored from a save before
	// creating another visual entity for the same host.
	owner = parent;
	spriteDeclName = declName;
	spriteEntityName = va( "%s_%s_billboard", parent->GetName(), prefix );
	idSpriteEntity* existing = GetEntity();
	if( existing && existing->GetSprite() &&
		idStr::Icmp( existing->GetSprite()->GetName(), declName ) == 0 )
	{
		spriteSpawnId = gameLocal.GetSpawnId( existing );
		configured = true;
		ownsEntity = false;
		return true;
	}

	Clear();
	owner = parent;
	spriteDeclName = declName;
	spriteEntityName = va( "%s_%s_billboard", parent->GetName(), prefix );
	configured = true;

	const idDecl* spriteDecl = declManager->FindType( DECL_SPRITE, declName, false );
	if( !spriteDecl || spriteDecl->GetState() != DS_PARSED )
	{
		gameLocal.Warning( "Sprite visual '%s' on '%s' references an unavailable sprite declaration",
			declName.c_str(), parent->GetName() );
		configured = false;
		return false;
	}

	// The authoritative server creates networked visuals. Pure clients bind
	// to the replicated child entity once its spawn snapshot arrives.
	if( networkSync && common->IsClient() && !common->IsServer() )
	{
		return true;
	}

	idDict args;
	args.Set( "name", spriteEntityName );
	args.Set( "sprite", declName );
	args.Set( "networkSync", networkSync ? "1" : "0" );

	struct spriteArgMap_t
	{
		const char* source;
		const char* alternate;
		const char* destination;
	};

	static const spriteArgMap_t spriteArgs[] =
	{
		{ "width", NULL, "width" },
		{ "height", NULL, "height" },
		{ "start_frame", "startFrame", "startFrame" },
		{ "start_on_spawn", "startOnSpawn", "startOnSpawn" },
		{ "frame_rate", "frameRate", "frameRate" },
		{ "playback", NULL, "playback" },
		{ "facing", NULL, "facing" }
	};

	const int numSpriteArgs = sizeof( spriteArgs ) / sizeof( spriteArgs[0] );
	for( int i = 0; i < numSpriteArgs; i++ )
	{
		idStr sourceKey = va( "%s_%s", prefix, spriteArgs[i].source );
		const idKeyValue* value = sourceArgs.FindKey( sourceKey );
		if( !value && spriteArgs[i].alternate )
		{
			sourceKey = va( "%s_%s", prefix, spriteArgs[i].alternate );
			value = sourceArgs.FindKey( sourceKey );
		}
		if( value )
		{
			args.Set( spriteArgs[i].destination, value->GetValue() );
		}
	}

	idVec3 origin = parent->GetPhysics()->GetOrigin();
	idAngles angles = parent->GetPhysics()->GetAxis().ToAngles();
	args.Set( "origin", va( "%f %f %f", origin.x, origin.y, origin.z ) );
	args.Set( "angles", va( "%f %f %f", angles.pitch, angles.yaw, angles.roll ) );

	idEntity* spawned = gameLocal.SpawnEntityType( idSpriteEntity::Type, &args );
	if( !spawned )
	{
		gameLocal.Warning( "Failed to spawn billboard visual '%s' for '%s'",
			declName.c_str(), parent->GetName() );
		configured = false;
		return false;
	}

	idSpriteEntity* sprite = static_cast<idSpriteEntity*>( spawned );
	spriteSpawnId = gameLocal.GetSpawnId( sprite );
	ownsEntity = true;

	idVec3 offset;
	idStr offsetKey = va( "%s_offset", prefix );
	sourceArgs.GetVector( offsetKey, "0 0 0", offset );

	sprite->Bind( parent, true );
	sprite->SetOrigin( offset );
	sprite->Show();
	SyncRenderFlags();
	return true;
}

void idSpriteVisual::Clear()
{
	idSpriteEntity* sprite = GetEntity();
	if( ownsEntity && sprite )
	{
		sprite->Hide();
		sprite->Unbind();
		sprite->PostEventMS( &EV_Remove, 0 );
	}
	RestoreOwnerModel();

	spriteSpawnId = 0;
	configured = false;
	ownsEntity = false;
	spriteDeclName.Clear();
	spriteEntityName.Clear();
}

void idSpriteVisual::SetHidden( bool hidden )
{
	idSpriteEntity* sprite = GetEntity();
	if( !sprite )
	{
		return;
	}

	if( hidden )
	{
		sprite->Hide();
	}
	else
	{
		sprite->Show();
	}
}

void idSpriteVisual::SyncRenderFlags()
{
	if( !owner )
	{
		return;
	}

	idSpriteEntity* sprite = GetEntity();
	renderEntity_t* source = owner->GetRenderEntity();
	renderEntity_t* destination = sprite ? sprite->GetRenderEntity() : NULL;
	if( !source || !destination )
	{
		return;
	}

	destination->suppressSurfaceInViewID = source->suppressSurfaceInViewID;
	destination->suppressShadowInViewID = source->suppressShadowInViewID;
	destination->suppressShadowInLightID = source->suppressShadowInLightID;
	destination->allowSurfaceInViewID = source->allowSurfaceInViewID;
	destination->weaponDepthHack = source->weaponDepthHack;
	destination->noShadow = source->noShadow;
	destination->noSelfShadow = source->noSelfShadow;

	destination->shaderParms[ SHADERPARM_RED ] = source->shaderParms[ SHADERPARM_RED ];
	destination->shaderParms[ SHADERPARM_GREEN ] = source->shaderParms[ SHADERPARM_GREEN ];
	destination->shaderParms[ SHADERPARM_BLUE ] = source->shaderParms[ SHADERPARM_BLUE ];
	destination->shaderParms[ SHADERPARM_ALPHA ] = source->shaderParms[ SHADERPARM_ALPHA ];
	sprite->UpdateVisuals();
}

void idSpriteVisual::SuppressEntityModel( idEntity* entity )
{
	if( !entity )
	{
		return;
	}

	entity->FreeModelDef();
	renderEntity_t* render = entity->GetRenderEntity();
	if( !render )
	{
		return;
	}

	// FreeModelDef has already detached the render-world model. Keep the
	// render entity's animator callback, joint array, and bounds intact:
	// damage effects, attachments, and weapon joint queries still use them.
	// A NULL hModel prevents the host mesh from being submitted.
	render->hModel = NULL;
	entity->UpdateVisuals();
}

void idSpriteVisual::CaptureOwnerModel()
{
	if( !owner )
	{
		return;
	}

	renderEntity_t* render = owner->GetRenderEntity();
	baseModel = render ? render->hModel : NULL;
}

void idSpriteVisual::SuppressOwnerModel()
{
	if( !owner )
	{
		return;
	}

	renderEntity_t* render = owner->GetRenderEntity();
	if( render && render->hModel )
	{
		baseModel = render->hModel;
	}
	SuppressEntityModel( owner );
}

void idSpriteVisual::RestoreOwnerModel()
{
	if( !owner || !baseModel )
	{
		return;
	}

	owner->FreeModelDef();
	renderEntity_t* render = owner->GetRenderEntity();
	if( render )
	{
		render->hModel = const_cast<idRenderModel*>( baseModel );
		owner->UpdateVisuals();
	}

	baseModel = NULL;
}

void idSpriteVisual::Save( idSaveGame* savefile ) const
{
	idSpriteEntity* sprite = GetEntity();
	savefile->WriteInt( sprite ? gameLocal.GetSpawnId( sprite ) : spriteSpawnId );
	savefile->WriteBool( configured );
	savefile->WriteBool( ownsEntity );
	savefile->WriteString( spriteDeclName );
	savefile->WriteString( spriteEntityName );
}

void idSpriteVisual::Restore( idRestoreGame* savefile )
{
	baseModel = NULL;
	savefile->ReadInt( spriteSpawnId );
	savefile->ReadBool( configured );
	savefile->ReadBool( ownsEntity );
	savefile->ReadString( spriteDeclName );
	savefile->ReadString( spriteEntityName );
}
