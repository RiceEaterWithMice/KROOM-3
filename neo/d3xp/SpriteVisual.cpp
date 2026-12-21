/*
===========================================================================

Doom 3 BFG Edition GPL Source Code
Copyright (C) 1993-2012 id Software LLC, a ZeniMax Media company.
Copyright (C) 2026 Justin Marshall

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

idSpriteVisual::idSpriteVisual()
{
	owner = NULL;
	spriteDecl = NULL;
	defaultSpriteDecl = NULL;
	defaultAutoPlay = true;
	activeMappedChannel = -1;
	activeMappedCycle = false;
	baseSpritePivot.Zero();
	baseSpritePivotOverride = false;
	memset( baseSpriteShaderParms, 0, sizeof( baseSpriteShaderParms ) );
	currentFrame = 0;
	frameOffset = 0;
	animationStartTime = 0;
	pausedElapsedTime = 0;
	frameRate = 0.0f;
	spriteWidth = 0.0f;
	spriteHeight = 0.0f;
	playbackMode = SPRITE_PLAYBACK_LOOP;
	facingMode = SPRITE_DECL_FACING_CAMERA;
	frameRateOverridden = false;
	playbackModeOverridden = false;
	facingModeOverridden = false;
	enabled = false;
	playing = false;
	paused = false;
	for( int i = 0; i < ANIM_NumAnimChannels; i++ )
	{
		animationChannels[i].cycle = false;
	}
}

void idSpriteVisual::Init( idAnimatedEntity* entity )
{
	owner = entity;
}

void idSpriteVisual::AddMapping( idList<spriteAnimationMapping_t>& mappings, const char* keySuffix, const char* declName )
{
	if( keySuffix == NULL || keySuffix[0] == '\0' || declName == NULL || declName[0] == '\0' )
	{
		return;
	}

	int channel = -1;
	const char* mappingName = keySuffix;
	if( !idStr::Icmpn( mappingName, "all_", 4 ) )
	{
		channel = ANIMCHANNEL_ALL;
		mappingName += 4;
	}
	else if( !idStr::Icmpn( mappingName, "torso_", 6 ) )
	{
		channel = ANIMCHANNEL_TORSO;
		mappingName += 6;
	}
	else if( !idStr::Icmpn( mappingName, "legs_", 5 ) )
	{
		channel = ANIMCHANNEL_LEGS;
		mappingName += 5;
	}
	else if( !idStr::Icmpn( mappingName, "head_", 5 ) )
	{
		channel = ANIMCHANNEL_HEAD;
		mappingName += 5;
	}
	else if( !idStr::Icmpn( mappingName, "eyelids_", 8 ) )
	{
		channel = ANIMCHANNEL_EYELIDS;
		mappingName += 8;
	}

	if( mappingName[0] == '\0' )
	{
		return;
	}

	const idDecl* decl = declManager->FindType( DECL_SPRITE, declName, false );
	if( decl == NULL || decl->GetState() != DS_PARSED )
	{
		gameLocal.Warning( "Entity '%s' has invalid sprite animation mapping '%s' -> '%s'",
			owner != NULL ? owner->name.c_str() : "<no owner>", mappingName, declName );
		return;
	}

	for( int i = 0; i < mappings.Num(); i++ )
	{
		if( mappings[i].channel == channel && !idStr::Icmp( mappings[i].name, mappingName ) )
		{
			mappings[i].decl = static_cast<const idDeclSprite*>( decl );
			return;
		}
	}

	spriteAnimationMapping_t mapping;
	mapping.name = mappingName;
	mapping.channel = channel;
	mapping.decl = static_cast<const idDeclSprite*>( decl );
	mappings.Append( mapping );
}

void idSpriteVisual::AddAnimationMappings( const idDict& args, const char* prefix, bool stateMapping )
{
	const idKeyValue* keyValue = args.MatchPrefix( prefix );
	while( keyValue != NULL )
	{
		const char* fullKey = keyValue->GetKey().c_str();
		const char* suffix = fullKey + idStr::Length( prefix );
		AddMapping( stateMapping ? stateMappings : animationMappings, suffix, keyValue->GetValue().c_str() );
		keyValue = args.MatchPrefix( prefix, keyValue );
	}
}

void idSpriteVisual::LoadAnimationMappings( const idDict& args, const char* declKey )
{
	animationMappings.Clear();
	stateMappings.Clear();

	idStr prefix = va( "%s_anim_", declKey );
	AddAnimationMappings( args, prefix.c_str(), false );

	prefix = va( "%s_state_", declKey );
	AddAnimationMappings( args, prefix.c_str(), true );
}

const idDeclSprite* idSpriteVisual::FindMapping( const idList<spriteAnimationMapping_t>& mappings, const char* name, int channel ) const
{
	if( name == NULL || name[0] == '\0' )
	{
		return NULL;
	}

	for( int i = 0; i < mappings.Num(); i++ )
	{
		if( mappings[i].channel == channel && !idStr::Icmp( mappings[i].name, name ) )
		{
			return mappings[i].decl;
		}
	}

	for( int i = 0; i < mappings.Num(); i++ )
	{
		if( mappings[i].channel == -1 && !idStr::Icmp( mappings[i].name, name ) )
		{
			return mappings[i].decl;
		}
	}

	return NULL;
}

void idSpriteVisual::SetAnimationState( int channel, const char* stateName )
{
	if( channel < 0 || channel >= ANIM_NumAnimChannels )
	{
		return;
	}

	const char* name = stateName != NULL ? stateName : "";
	const idDeclSprite* mappedDecl = FindMapping( stateMappings, name, channel );
	const bool sameActiveMapping = mappedDecl != NULL && activeMappedChannel == channel &&
		!activeMappedCycle && spriteDecl == mappedDecl &&
		!idStr::Icmp( activeMappedAnimation, name );

	animationChannels[channel].stateName = name;
	animationChannels[channel].animationName.Clear();
	animationChannels[channel].cycle = false;
	RefreshMappedAnimation();

	if( sameActiveMapping && activeMappedChannel == channel && !activeMappedCycle &&
		!idStr::Icmp( activeMappedAnimation, name ) )
	{
		Play( true );
	}
}

void idSpriteVisual::PlayMappedAnimation( int channel, const char* animationName, bool cycle )
{
	if( channel < 0 || channel >= ANIM_NumAnimChannels )
	{
		return;
	}

	const char* name = animationName != NULL ? animationName : "";
	const idDeclSprite* mappedDecl = FindMapping( animationMappings, name, channel );
	const bool sameActiveMapping = mappedDecl != NULL && activeMappedChannel == channel &&
		activeMappedCycle == cycle && spriteDecl == mappedDecl &&
		!idStr::Icmp( activeMappedAnimation, name );

	animationChannels[channel].animationName = name;
	animationChannels[channel].cycle = cycle;
	RefreshMappedAnimation();

	// The native animator restarts an explicitly requested PlayAnim even if the
	// same animation was already active. Match that behavior without letting a
	// lower-priority channel restart a currently visible higher-priority clip.
	if( sameActiveMapping && activeMappedChannel == channel && activeMappedCycle == cycle &&
		!idStr::Icmp( activeMappedAnimation, name ) )
	{
		Play( true );
	}
}

void idSpriteVisual::ResetMappedAnimations()
{
	const bool hadMappedAnimation = activeMappedChannel >= 0;
	ResetAnimationChannels();

	if( hadMappedAnimation && defaultSpriteDecl != NULL )
	{
		if( spriteDecl != defaultSpriteDecl )
		{
			ActivateSprite( defaultSpriteDecl );
		}
		if( !playbackModeOverridden )
		{
			playbackMode = defaultSpriteDecl->GetPlaybackMode();
		}
		if( defaultAutoPlay )
		{
			Play( true );
		}
		else
		{
			Stop();
		}
	}
	else
	{
		RefreshMappedAnimation();
	}
}

void idSpriteVisual::SyncMappedAnimation( int channel, const char* animationName, bool cycle )
{
	if( channel < 0 || channel >= ANIM_NumAnimChannels )
	{
		return;
	}

	const char* name = animationName != NULL ? animationName : "";
	if( name[0] == '\0' )
	{
		ClearMappedAnimation( channel );
		return;
	}

	// Channel synchronization can happen repeatedly while native channels
	// converge. Update the selected channel without treating every sync as a
	// new PlayAnim request (which would restart the sprite every time).
	animationChannels[channel].animationName = name;
	animationChannels[channel].cycle = cycle;
	RefreshMappedAnimation();
}

void idSpriteVisual::ClearMappedAnimation( int channel )
{
	if( channel < 0 || channel >= ANIM_NumAnimChannels )
	{
		return;
	}

	animationChannels[channel].stateName.Clear();
	animationChannels[channel].animationName.Clear();
	animationChannels[channel].cycle = false;
	RefreshMappedAnimation();
}

void idSpriteVisual::StopMappedAnimation( int channel )
{
	if( channel < 0 || channel >= ANIM_NumAnimChannels )
	{
		return;
	}

	// idAnimator::Clear ends the current channel, regardless of whether its
	// sprite was selected by an animation-name or actor-state mapping.
	animationChannels[channel].stateName.Clear();
	animationChannels[channel].animationName.Clear();
	animationChannels[channel].cycle = false;
	RefreshMappedAnimation();
}

bool idSpriteVisual::SetAnimationMapping( const char* animationName, const char* spriteDeclName, int channel )
{
	if( animationName == NULL || animationName[0] == '\0' || spriteDeclName == NULL ||
		spriteDeclName[0] == '\0' || defaultSpriteDecl == NULL ||
		channel < -1 || channel >= ANIM_NumAnimChannels )
	{
		return false;
	}

	const idDecl* decl = declManager->FindType( DECL_SPRITE, spriteDeclName, false );
	if( decl == NULL || decl->GetState() != DS_PARSED )
	{
		return false;
	}

	if( channel == -1 )
	{
		AddMapping( animationMappings, animationName, spriteDeclName );
		AddMapping( stateMappings, animationName, spriteDeclName );
	}
	else
	{
		const char* channelName = channel == ANIMCHANNEL_ALL ? "all_" :
			channel == ANIMCHANNEL_TORSO ? "torso_" :
			channel == ANIMCHANNEL_LEGS ? "legs_" :
			channel == ANIMCHANNEL_HEAD ? "head_" : "eyelids_";
		idStr key = va( "%s%s", channelName, animationName );
		AddMapping( animationMappings, key.c_str(), spriteDeclName );
		AddMapping( stateMappings, key.c_str(), spriteDeclName );
	}

	RefreshMappedAnimation();
	return true;
}

void idSpriteVisual::ClearAnimationMappings()
{
	const bool hadMappedAnimation = activeMappedChannel >= 0;
	animationMappings.Clear();
	stateMappings.Clear();
	ResetAnimationChannels();
	if( hadMappedAnimation && defaultSpriteDecl != NULL )
	{
		if( spriteDecl != defaultSpriteDecl )
		{
			ActivateSprite( defaultSpriteDecl );
		}
		if( !playbackModeOverridden )
		{
			playbackMode = defaultSpriteDecl->GetPlaybackMode();
		}
		if( defaultAutoPlay )
		{
			Play( true );
		}
		else
		{
			Stop();
		}
	}
	else
	{
		RefreshMappedAnimation();
	}
}

void idSpriteVisual::ResetAnimationChannels()
{
	for( int i = 0; i < ANIM_NumAnimChannels; i++ )
	{
		animationChannels[i].stateName.Clear();
		animationChannels[i].animationName.Clear();
		animationChannels[i].cycle = false;
	}
	activeMappedAnimation.Clear();
	activeMappedChannel = -1;
	activeMappedCycle = false;
}

void idSpriteVisual::RefreshMappedAnimation()
{
	// A full-body billboard has one visible animation. Prefer an explicit
	// all-body animation, then torso actions, then leg locomotion, then head.
	const int channelOrder[] = { ANIMCHANNEL_ALL, ANIMCHANNEL_TORSO, ANIMCHANNEL_LEGS, ANIMCHANNEL_HEAD, ANIMCHANNEL_EYELIDS };
	const idDeclSprite* selectedDecl = NULL;
	const char* selectedName = "";
	int selectedChannel = -1;
	bool selectedCycle = false;
	spritePlaybackMode_t selectedPlayback = SPRITE_PLAYBACK_LOOP;

	for( int order = 0; order < sizeof( channelOrder ) / sizeof( channelOrder[0] ); order++ )
	{
		const int channel = channelOrder[order];
		const spriteAnimationChannel_t& state = animationChannels[channel];

		if( state.animationName.Length() > 0 )
		{
			selectedDecl = FindMapping( animationMappings, state.animationName, channel );
			if( selectedDecl != NULL )
			{
				selectedName = state.animationName;
				selectedChannel = channel;
				selectedCycle = state.cycle;
				selectedPlayback = selectedCycle ? SPRITE_PLAYBACK_LOOP : SPRITE_PLAYBACK_ONCE;
				break;
			}
		}

		if( state.stateName.Length() > 0 )
		{
			selectedDecl = FindMapping( stateMappings, state.stateName, channel );
			if( selectedDecl != NULL )
			{
				selectedName = state.stateName;
				selectedChannel = channel;
				selectedCycle = false;
				selectedPlayback = selectedDecl->GetPlaybackMode();
				break;
			}
		}
	}

	if( selectedDecl != NULL )
	{
		const bool changed = selectedDecl != spriteDecl ||
			activeMappedChannel != selectedChannel ||
			idStr::Icmp( activeMappedAnimation, selectedName ) != 0 ||
			activeMappedCycle != selectedCycle;
		if( changed )
		{
			ActivateSprite( selectedDecl );
			if( !playbackModeOverridden )
			{
				playbackMode = selectedPlayback;
			}
			Play( true );
		}
		activeMappedAnimation = selectedName;
		activeMappedChannel = selectedChannel;
		activeMappedCycle = selectedCycle;
		return;
	}

	const bool hadMappedAnimation = activeMappedChannel >= 0;
	activeMappedAnimation.Clear();
	activeMappedChannel = -1;
	activeMappedCycle = false;
	if( defaultSpriteDecl != NULL )
	{
		if( spriteDecl != defaultSpriteDecl )
		{
			ActivateSprite( defaultSpriteDecl );
		}
		if( !playbackModeOverridden )
		{
			playbackMode = defaultSpriteDecl->GetPlaybackMode();
		}
		if( hadMappedAnimation )
		{
			if( defaultAutoPlay )
			{
				Play( true );
			}
			else
			{
				Stop();
			}
		}
		else if( defaultAutoPlay && !playing )
		{
			Play( false );
		}
		else if( !defaultAutoPlay && playing )
		{
			Stop();
		}
	}
}

bool idSpriteVisual::ConfigureFromSpawnArgs( const idDict& args, const char* declKey )
{
	if( declKey == NULL || declKey[0] == '\0' )
	{
		return false;
	}

	const char* declName = args.GetString( declKey, "" );
	if( declName[0] == '\0' )
	{
		ClearSprite( true );
		return false;
	}

	ResetAnimationChannels();
	frameRateOverridden = false;
	playbackModeOverridden = false;
	facingModeOverridden = false;
	frameRate = 0.0f;
	playbackMode = SPRITE_PLAYBACK_LOOP;
	facingMode = SPRITE_DECL_FACING_CAMERA;
	spriteWidth = 0.0f;
	spriteHeight = 0.0f;

	if( !SetSprite( declName ) )
	{
		gameLocal.Warning( "Entity '%s' could not load sprite declaration '%s' from '%s'",
			owner != NULL ? owner->name.c_str() : "<no owner>", declName, declKey );
		ClearSprite( true );
		return false;
	}

	LoadAnimationMappings( args, declKey );
	defaultAutoPlay = args.GetBool( va( "%s_startOnSpawn", declKey ), "1" );

	if( defaultSpriteDecl == NULL )
	{
		if( animationMappings.Num() > 0 || stateMappings.Num() > 0 )
		{
			gameLocal.Warning( "Entity '%s' defines sprite animation mappings but has no '%s' default sprite declaration",
				owner != NULL ? owner->name.c_str() : "<no owner>", declKey );
		}
		return false;
	}

	ActivateSprite( defaultSpriteDecl );

	idStr key = va( "%s_width", declKey );
	spriteWidth = args.GetFloat( key, "0" );
	key = va( "%s_height", declKey );
	spriteHeight = args.GetFloat( key, "0" );

	key = va( "%s_frameRate", declKey );
	if( args.FindKey( key ) != NULL )
	{
		SetFrameRate( args.GetFloat( key, "0" ) );
	}

	key = va( "%s_playback", declKey );
	const char* playback = args.GetString( key, "" );
	if( !idStr::Icmp( playback, "loop" ) )
	{
		SetPlaybackMode( SPRITE_PLAYBACK_LOOP );
	}
	else if( !idStr::Icmp( playback, "once" ) )
	{
		SetPlaybackMode( SPRITE_PLAYBACK_ONCE );
	}
	else if( !idStr::Icmp( playback, "pingpong" ) )
	{
		SetPlaybackMode( SPRITE_PLAYBACK_PINGPONG );
	}

	key = va( "%s_facing", declKey );
	const char* facing = args.GetString( key, "" );
	if( !idStr::Icmp( facing, "camera" ) )
	{
		SetFacingMode( SPRITE_DECL_FACING_CAMERA );
	}
	else if( !idStr::Icmp( facing, "upright" ) )
	{
		SetFacingMode( SPRITE_DECL_FACING_UPRIGHT );
	}
	else if( !idStr::Icmp( facing, "directional" ) )
	{
		SetFacingMode( SPRITE_DECL_FACING_DIRECTIONAL );
	}

	SetSize( spriteWidth, spriteHeight );

	key = va( "%s_startFrame", declKey );
	if( args.FindKey( key ) != NULL )
	{
		SetFrame( args.GetInt( key, "0" ) );
	}

	if( defaultAutoPlay )
	{
		Play( false );
	}
	else
	{
		Stop();
	}

	RefreshMappedAnimation();
	return true;
}

bool idSpriteVisual::SetSprite( const char* declName )
{
	if( declName == NULL || declName[0] == '\0' )
	{
		return false;
	}

	const idDecl* decl = declManager->FindType( DECL_SPRITE, declName, false );
	if( decl == NULL || decl->GetState() != DS_PARSED )
	{
		return false;
	}

	return SetSprite( static_cast<const idDeclSprite*>( decl ) );
}

bool idSpriteVisual::SetSprite( const idDeclSprite* decl )
{
	if( owner == NULL || decl == NULL || decl->GetState() != DS_PARSED || owner->GetRenderEntity() == NULL )
	{
		return false;
	}

	defaultSpriteDecl = decl;
	defaultSpriteDeclName = decl->GetName();
	ActivateSprite( decl );
	return true;
}

void idSpriteVisual::ActivateSprite( const idDeclSprite* decl )
{
	if( owner == NULL || decl == NULL || decl->GetState() != DS_PARSED || owner->GetRenderEntity() == NULL )
	{
		return;
	}

	if( !enabled )
	{
		CaptureBaseRenderState();
	}

	spriteDecl = decl;
	spriteDeclName = decl->GetName();
	currentFrame = 0;
	frameOffset = 0;
	animationStartTime = gameLocal.time;
	pausedElapsedTime = 0;
	if( !frameRateOverridden )
	{
		frameRate = decl->GetFrameRate();
	}
	if( !playbackModeOverridden )
	{
		playbackMode = decl->GetPlaybackMode();
	}
	if( !facingModeOverridden )
	{
		facingMode = decl->GetFacingMode();
	}
	// Keep entity size overrides when switching between mapped sprite clips.
	enabled = true;
	playing = false;
	paused = false;

	Apply();
}

void idSpriteVisual::ClearSprite( bool restoreModel )
{
	if( !enabled )
	{
		animationMappings.Clear();
		stateMappings.Clear();
		ResetAnimationChannels();
		defaultSpriteDecl = NULL;
		defaultSpriteDeclName.Clear();
		return;
	}

	enabled = false;
	playing = false;
	paused = false;
	spriteDecl = NULL;
	spriteDeclName.Clear();
	defaultSpriteDecl = NULL;
	defaultSpriteDeclName.Clear();
	animationMappings.Clear();
	stateMappings.Clear();
	ResetAnimationChannels();

	if( restoreModel && owner != NULL )
	{
		// Restore even an empty model name: an entity may have had no native
		// render model before the sprite was selected.
		const idStr restoreName = baseModelName;
		owner->SetModel( restoreName.c_str() );
	}

	if( owner != NULL )
	{
		RestoreBaseRenderState();
		baseModelName.Clear();
		baseCustomShaderName.Clear();
		owner->UpdateVisuals();
		owner->ClearPVSAreas();
		if( owner->IsType( idActor::Type ) )
		{
			static_cast<idActor*>( owner )->UpdateSpriteVisualAttachments();
		}
	}
}

void idSpriteVisual::SetBaseModelName( const char* modelName )
{
	if( enabled && modelName != NULL &&
		idStr::Icmp( modelName, "_SPRITE" ) != 0 )
	{
		baseModelName = modelName;
	}
}


void idSpriteVisual::CaptureBaseRenderState()
{
	if( owner == NULL )
	{
		return;
	}

	const renderEntity_t* render = owner->GetRenderEntity();
	if( render == NULL )
	{
		return;
	}

	baseModelName = render->hModel != NULL ? render->hModel->Name() : "";
	baseCustomShaderName = render->customShader != NULL ? render->customShader->GetName() : "";
	baseSpritePivot = render->spritePivot;
	baseSpritePivotOverride = render->spritePivotOverride;
	baseSpriteShaderParms[0] = render->shaderParms[ SHADERPARM_SPRITE_WIDTH ];
	baseSpriteShaderParms[1] = render->shaderParms[ SHADERPARM_SPRITE_HEIGHT ];
	baseSpriteShaderParms[2] = render->shaderParms[ SHADERPARM_SPRITE_FRAME ];
	baseSpriteShaderParms[3] = render->shaderParms[ SHADERPARM_SPRITE_FACING ];
}

void idSpriteVisual::RestoreBaseRenderState()
{
	if( owner == NULL )
	{
		return;
	}

	renderEntity_t* render = owner->GetRenderEntity();
	if( render == NULL )
	{
		return;
	}

	render->customShader = baseCustomShaderName.Length() > 0 ?
		declManager->FindMaterial( baseCustomShaderName.c_str(), false ) : NULL;
	render->spritePivot = baseSpritePivot;
	render->spritePivotOverride = baseSpritePivotOverride;
	render->shaderParms[ SHADERPARM_SPRITE_WIDTH ] = baseSpriteShaderParms[0];
	render->shaderParms[ SHADERPARM_SPRITE_HEIGHT ] = baseSpriteShaderParms[1];
	render->shaderParms[ SHADERPARM_SPRITE_FRAME ] = baseSpriteShaderParms[2];
	render->shaderParms[ SHADERPARM_SPRITE_FACING ] = baseSpriteShaderParms[3];
	owner->UpdateVisuals();
}

void idSpriteVisual::Apply()
{
	if( !enabled || owner == NULL || spriteDecl == NULL )
	{
		return;
	}

	// Change only the render model. The native idAnimator model remains intact.
	owner->idEntity::SetModel( "_SPRITE" );
	ApplyRenderState();
}

void idSpriteVisual::ApplyRenderState()
{
	if( !enabled || owner == NULL || spriteDecl == NULL )
	{
		return;
	}

	renderEntity_t* render = owner->GetRenderEntity();
	if( render == NULL )
	{
		return;
	}

	const idMaterial* spriteMaterial = spriteDecl->GetMaterial();
	const idDeclSkin* skin = owner->GetSkin();
	if( skin != NULL )
	{
		// Honor a skin mapping even when it intentionally resolves to no material.
		spriteMaterial = skin->RemapShaderBySkin( spriteMaterial );
	}
	render->customShader = spriteMaterial;
	render->spritePivot = spriteDecl->GetPivot();
	render->spritePivotOverride = spriteDecl->HasPivotOverride();
	render->shaderParms[ SHADERPARM_SPRITE_FRAME ] = ( float )currentFrame;
	render->shaderParms[ SHADERPARM_SPRITE_FACING ] = ( float )facingMode;
	render->shaderParms[ SHADERPARM_SPRITE_WIDTH ] = spriteWidth;
	render->shaderParms[ SHADERPARM_SPRITE_HEIGHT ] = spriteHeight;

	UpdateSpriteBounds();
	owner->UpdateVisuals();
	if( owner->IsType( idActor::Type ) )
	{
		static_cast<idActor*>( owner )->UpdateSpriteVisualAttachments();
	}
}

int idSpriteVisual::GetPlaybackFrameCount() const
{
	if( spriteDecl == NULL )
	{
		return 1;
	}

	const int authoredFrameCount = spriteDecl->GetDeclaredFrameCount();
	if( authoredFrameCount > 0 )
	{
		return facingMode == SPRITE_DECL_FACING_DIRECTIONAL ?
			Min( authoredFrameCount, Max( 1, spriteDecl->GetAtlasColumns() ) ) : authoredFrameCount;
	}

	if( facingMode == SPRITE_DECL_FACING_DIRECTIONAL )
	{
		return Max( 1, spriteDecl->GetAtlasColumns() );
	}

	return Max( 1, spriteDecl->GetAtlasColumns() * spriteDecl->GetAtlasRows() );
}

void idSpriteVisual::SetRenderFrame( int frame )
{
	if( !enabled || owner == NULL )
	{
		return;
	}

	const int frameCount = GetPlaybackFrameCount();
	currentFrame = idMath::ClampInt( 0, Max( 0, frameCount - 1 ), frame );

	renderEntity_t* render = owner->GetRenderEntity();
	if( render != NULL && render->shaderParms[ SHADERPARM_SPRITE_FRAME ] != ( float )currentFrame )
	{
		render->shaderParms[ SHADERPARM_SPRITE_FRAME ] = ( float )currentFrame;
		owner->UpdateVisuals();
	}
}

void idSpriteVisual::UpdateBounds()
{
	if( owner == NULL )
	{
		return;
	}

	renderEntity_t* render = owner->GetRenderEntity();
	if( render == NULL || render->hModel == NULL )
	{
		return;
	}

	render->bounds = render->hModel->Bounds( render );
}

void idSpriteVisual::UpdateSpriteBounds()
{
	UpdateBounds();
	if( owner != NULL )
	{
		owner->ClearPVSAreas();
	}
}

void idSpriteVisual::Play( bool restart )
{
	if( !enabled )
	{
		return;
	}

	if( restart )
	{
		SetRenderFrame( 0 );
	}

	frameOffset = currentFrame;
	animationStartTime = gameLocal.time;
	pausedElapsedTime = 0;
	playing = true;
	paused = false;
}

void idSpriteVisual::Pause()
{
	if( playing && !paused )
	{
		pausedElapsedTime = Max( 0, gameLocal.time - animationStartTime );
		paused = true;
	}
}

void idSpriteVisual::Resume()
{
	if( playing && paused )
	{
		animationStartTime = gameLocal.time - pausedElapsedTime;
		pausedElapsedTime = 0;
		paused = false;
	}
}

void idSpriteVisual::Stop()
{
	playing = false;
	paused = false;
	pausedElapsedTime = 0;
	SetRenderFrame( 0 );
	frameOffset = currentFrame;
	animationStartTime = gameLocal.time;
}

void idSpriteVisual::SetFrame( int frame )
{
	SetRenderFrame( frame );
	frameOffset = currentFrame;
	animationStartTime = gameLocal.time;
	pausedElapsedTime = 0;
}

void idSpriteVisual::SetFrameRate( float framesPerSecond )
{
	frameRate = ( framesPerSecond >= 0.0f && framesPerSecond <= 10000.0f ) ? framesPerSecond : 0.0f;
	frameRateOverridden = true;
	if( playing )
	{
		frameOffset = currentFrame;
		animationStartTime = gameLocal.time;
		pausedElapsedTime = 0;
	}
}

void idSpriteVisual::SetPlaybackMode( spritePlaybackMode_t mode )
{
	playbackMode = ( mode >= SPRITE_PLAYBACK_LOOP && mode <= SPRITE_PLAYBACK_PINGPONG ) ?
		mode : SPRITE_PLAYBACK_LOOP;
	playbackModeOverridden = true;
}

bool idSpriteVisual::SetShaderParm( int parmnum, float value )
{
	if( !enabled )
	{
		return false;
	}

	switch( parmnum )
	{
		case SHADERPARM_SPRITE_WIDTH:
			SetSize( value, spriteHeight );
			return true;

		case SHADERPARM_SPRITE_HEIGHT:
			SetSize( spriteWidth, value );
			return true;

		case SHADERPARM_SPRITE_FRAME:
			SetFrame( idMath::Ftoi( value ) );
			return true;

		case SHADERPARM_SPRITE_FACING:
			SetFacingMode( ( spriteDeclFacingMode_t )idMath::ClampInt(
				SPRITE_DECL_FACING_CAMERA, SPRITE_DECL_FACING_DIRECTIONAL, idMath::Ftoi( value ) ) );
			return true;

		default:
			return false;
	}
}

void idSpriteVisual::RefreshMaterial()
{
	if( enabled )
	{
		ApplyRenderState();
	}
}

void idSpriteVisual::SetFacingMode( spriteDeclFacingMode_t mode )
{
	facingMode = ( mode >= SPRITE_DECL_FACING_CAMERA && mode <= SPRITE_DECL_FACING_DIRECTIONAL ) ?
		mode : SPRITE_DECL_FACING_CAMERA;
	facingModeOverridden = true;

	if( enabled )
	{
		ApplyRenderState();
	}
}

void idSpriteVisual::SetSize( float width, float height )
{
	spriteWidth = width > 0.0f ? width : 0.0f;
	spriteHeight = height > 0.0f ? height : 0.0f;
	if( enabled )
	{
		ApplyRenderState();
	}
}

void idSpriteVisual::Update( int currentTime )
{
	if( !enabled || !playing || paused || frameRate <= 0.0f || owner == NULL )
	{
		return;
	}

	const int frameCount = GetPlaybackFrameCount();
	if( frameCount <= 1 )
	{
		SetRenderFrame( 0 );
		return;
	}

	const int elapsed = Max( 0, currentTime - animationStartTime );
	const int advance = Max( 0, ( int )( ( elapsed * frameRate ) / 1000.0f ) );
	int frame = frameOffset;

	switch( playbackMode )
	{
		case SPRITE_PLAYBACK_ONCE:
		{
			frame = frameOffset + advance;
			if( frame >= frameCount )
			{
				frame = frameCount - 1;
				playing = false;
			}
			break;
		}

		case SPRITE_PLAYBACK_PINGPONG:
		{
			const int period = Max( 1, frameCount * 2 - 2 );
			int position = ( frameOffset + advance ) % period;
			if( position >= frameCount )
			{
				position = period - position;
			}
			frame = position;
			break;
		}

		case SPRITE_PLAYBACK_LOOP:
		default:
		{
			frame = ( frameOffset + advance ) % frameCount;
			break;
		}
	}

	SetRenderFrame( frame );
}

void idSpriteVisual::Save( idSaveGame* savefile ) const
{
	savefile->WriteBool( enabled );
	savefile->WriteString( spriteDeclName );
	savefile->WriteString( defaultSpriteDeclName );
	savefile->WriteBool( defaultAutoPlay );
	savefile->WriteString( activeMappedAnimation );
	savefile->WriteInt( activeMappedChannel );
	savefile->WriteBool( activeMappedCycle );
	for( int i = 0; i < ANIM_NumAnimChannels; i++ )
	{
		savefile->WriteString( animationChannels[i].stateName );
		savefile->WriteString( animationChannels[i].animationName );
		savefile->WriteBool( animationChannels[i].cycle );
	}

	savefile->WriteInt( animationMappings.Num() );
	for( int i = 0; i < animationMappings.Num(); i++ )
	{
		savefile->WriteString( animationMappings[i].name );
		savefile->WriteInt( animationMappings[i].channel );
		savefile->WriteString( animationMappings[i].decl->GetName() );
	}
	savefile->WriteInt( stateMappings.Num() );
	for( int i = 0; i < stateMappings.Num(); i++ )
	{
		savefile->WriteString( stateMappings[i].name );
		savefile->WriteInt( stateMappings[i].channel );
		savefile->WriteString( stateMappings[i].decl->GetName() );
	}

	savefile->WriteString( baseModelName );
	savefile->WriteString( baseCustomShaderName );
	savefile->WriteVec2( baseSpritePivot );
	savefile->WriteBool( baseSpritePivotOverride );
	for( int i = 0; i < 4; i++ )
	{
		savefile->WriteFloat( baseSpriteShaderParms[i] );
	}
	savefile->WriteInt( currentFrame );
	savefile->WriteInt( frameOffset );
	savefile->WriteInt( animationStartTime );
	savefile->WriteInt( pausedElapsedTime );
	savefile->WriteFloat( frameRate );
	savefile->WriteFloat( spriteWidth );
	savefile->WriteFloat( spriteHeight );
	savefile->WriteInt( ( int )playbackMode );
	savefile->WriteInt( ( int )facingMode );
	savefile->WriteBool( frameRateOverridden );
	savefile->WriteBool( playbackModeOverridden );
	savefile->WriteBool( facingModeOverridden );
	savefile->WriteBool( playing );
	savefile->WriteBool( paused );
}

void idSpriteVisual::Restore( idRestoreGame* savefile )
{
	savefile->ReadBool( enabled );
	savefile->ReadString( spriteDeclName );
	savefile->ReadString( defaultSpriteDeclName );
	savefile->ReadBool( defaultAutoPlay );
	savefile->ReadString( activeMappedAnimation );
	savefile->ReadInt( activeMappedChannel );
	savefile->ReadBool( activeMappedCycle );
	for( int i = 0; i < ANIM_NumAnimChannels; i++ )
	{
		savefile->ReadString( animationChannels[i].stateName );
		savefile->ReadString( animationChannels[i].animationName );
		savefile->ReadBool( animationChannels[i].cycle );
	}

	animationMappings.Clear();
	int mappingCount = 0;
	savefile->ReadInt( mappingCount );
	mappingCount = idMath::ClampInt( 0, 256, mappingCount );
	for( int i = 0; i < mappingCount; i++ )
	{
		idStr mappingName;
		idStr declName;
		int channel;
		savefile->ReadString( mappingName );
		savefile->ReadInt( channel );
		savefile->ReadString( declName );
		const idDecl* decl = declManager->FindType( DECL_SPRITE, declName, false );
		if( decl != NULL && decl->GetState() == DS_PARSED )
		{
			spriteAnimationMapping_t mapping;
			mapping.name = mappingName;
			mapping.channel = channel;
			mapping.decl = static_cast<const idDeclSprite*>( decl );
			animationMappings.Append( mapping );
		}
	}
	stateMappings.Clear();
	savefile->ReadInt( mappingCount );
	mappingCount = idMath::ClampInt( 0, 256, mappingCount );
	for( int i = 0; i < mappingCount; i++ )
	{
		idStr mappingName;
		idStr declName;
		int channel;
		savefile->ReadString( mappingName );
		savefile->ReadInt( channel );
		savefile->ReadString( declName );
		const idDecl* decl = declManager->FindType( DECL_SPRITE, declName, false );
		if( decl != NULL && decl->GetState() == DS_PARSED )
		{
			spriteAnimationMapping_t mapping;
			mapping.name = mappingName;
			mapping.channel = channel;
			mapping.decl = static_cast<const idDeclSprite*>( decl );
			stateMappings.Append( mapping );
		}
	}

	savefile->ReadString( baseModelName );
	savefile->ReadString( baseCustomShaderName );
	savefile->ReadVec2( baseSpritePivot );
	savefile->ReadBool( baseSpritePivotOverride );
	for( int i = 0; i < 4; i++ )
	{
		savefile->ReadFloat( baseSpriteShaderParms[i] );
	}
	savefile->ReadInt( currentFrame );
	savefile->ReadInt( frameOffset );
	savefile->ReadInt( animationStartTime );
	savefile->ReadInt( pausedElapsedTime );
	savefile->ReadFloat( frameRate );
	savefile->ReadFloat( spriteWidth );
	savefile->ReadFloat( spriteHeight );

	int mode;
	savefile->ReadInt( mode );
	playbackMode = mode >= SPRITE_PLAYBACK_LOOP && mode <= SPRITE_PLAYBACK_PINGPONG ?
		( spritePlaybackMode_t )mode : SPRITE_PLAYBACK_LOOP;

	savefile->ReadInt( mode );
	facingMode = mode >= SPRITE_DECL_FACING_CAMERA && mode <= SPRITE_DECL_FACING_DIRECTIONAL ?
		( spriteDeclFacingMode_t )mode : SPRITE_DECL_FACING_CAMERA;

	savefile->ReadBool( frameRateOverridden );
	savefile->ReadBool( playbackModeOverridden );
	savefile->ReadBool( facingModeOverridden );

	savefile->ReadBool( playing );
	savefile->ReadBool( paused );

	spriteDecl = NULL;
	defaultSpriteDecl = NULL;
	if( defaultSpriteDeclName.Length() > 0 )
	{
		const idDecl* decl = declManager->FindType( DECL_SPRITE, defaultSpriteDeclName, false );
		if( decl != NULL && decl->GetState() == DS_PARSED )
		{
			defaultSpriteDecl = static_cast<const idDeclSprite*>( decl );
		}
	}
	if( enabled && spriteDeclName.Length() > 0 )
	{
		const idDecl* decl = declManager->FindType( DECL_SPRITE, spriteDeclName, false );
		if( decl != NULL && decl->GetState() == DS_PARSED )
		{
			spriteDecl = static_cast<const idDeclSprite*>( decl );
		}
	}

	if( spriteDecl == NULL )
	{
		enabled = false;
		playing = false;
		paused = false;
		return;
	}

	Apply();
	SetRenderFrame( currentFrame );
}


void idSpriteVisual::WriteToSnapshot( idBitMsg& msg ) const
{
	msg.WriteBits( enabled ? 1 : 0, 1 );
	if( !enabled || spriteDecl == NULL )
	{
		return;
	}

	msg.WriteLong( gameLocal.ServerRemapDecl( -1, DECL_SPRITE, spriteDecl->Index() ) );
	msg.WriteLong( defaultSpriteDecl != NULL ?
		gameLocal.ServerRemapDecl( -1, DECL_SPRITE, defaultSpriteDecl->Index() ) : -1 );
	msg.WriteLong( currentFrame );
	msg.WriteLong( frameOffset );
	msg.WriteLong( animationStartTime );
	msg.WriteLong( pausedElapsedTime );
	msg.WriteFloat( frameRate );
	msg.WriteFloat( spriteWidth );
	msg.WriteFloat( spriteHeight );
	msg.WriteBits( ( int )playbackMode, 2 );
	msg.WriteBits( ( int )facingMode, 2 );
	msg.WriteBits( playing ? 1 : 0, 1 );
	msg.WriteBits( paused ? 1 : 0, 1 );
	msg.WriteBits( frameRateOverridden ? 1 : 0, 1 );
	msg.WriteBits( playbackModeOverridden ? 1 : 0, 1 );
	msg.WriteBits( facingModeOverridden ? 1 : 0, 1 );
}

void idSpriteVisual::ReadFromSnapshot( const idBitMsg& msg )
{
	const bool snapshotEnabled = msg.ReadBits( 1 ) != 0;
	if( !snapshotEnabled )
	{
		ClearSprite( true );
		return;
	}

	const int declIndex = gameLocal.ClientRemapDecl( DECL_SPRITE, msg.ReadLong() );
	const int defaultDeclIndex = gameLocal.ClientRemapDecl( DECL_SPRITE, msg.ReadLong() );
	const int snapshotFrame = msg.ReadLong();
	const int snapshotFrameOffset = msg.ReadLong();
	const int snapshotAnimationStartTime = msg.ReadLong();
	const int snapshotPausedElapsedTime = Max( 0, msg.ReadLong() );
	float snapshotFrameRate = msg.ReadFloat();
	const float snapshotWidth = msg.ReadFloat();
	const float snapshotHeight = msg.ReadFloat();
	int snapshotPlaybackMode = msg.ReadBits( 2 );
	int snapshotFacingMode = msg.ReadBits( 2 );
	const bool snapshotPlaying = msg.ReadBits( 1 ) != 0;
	const bool snapshotPaused = msg.ReadBits( 1 ) != 0;
	const bool snapshotFrameRateOverridden = msg.ReadBits( 1 ) != 0;
	const bool snapshotPlaybackModeOverridden = msg.ReadBits( 1 ) != 0;
	const bool snapshotFacingModeOverridden = msg.ReadBits( 1 ) != 0;

	if( !( snapshotFrameRate >= 0.0f && snapshotFrameRate <= 10000.0f ) )
	{
		snapshotFrameRate = 0.0f;
	}
	if( snapshotPlaybackMode < SPRITE_PLAYBACK_LOOP || snapshotPlaybackMode > SPRITE_PLAYBACK_PINGPONG )
	{
		snapshotPlaybackMode = SPRITE_PLAYBACK_LOOP;
	}
	if( snapshotFacingMode < SPRITE_DECL_FACING_CAMERA || snapshotFacingMode > SPRITE_DECL_FACING_DIRECTIONAL )
	{
		snapshotFacingMode = SPRITE_DECL_FACING_CAMERA;
	}

	const idDecl* snapshotDecl = NULL;
	const idDecl* snapshotDefaultDecl = NULL;
	if( defaultDeclIndex >= 0 && defaultDeclIndex < declManager->GetNumDecls( DECL_SPRITE ) )
	{
		snapshotDefaultDecl = declManager->DeclByIndex( DECL_SPRITE, defaultDeclIndex );
	}
	if( declIndex >= 0 && declIndex < declManager->GetNumDecls( DECL_SPRITE ) )
	{
		snapshotDecl = declManager->DeclByIndex( DECL_SPRITE, declIndex );
	}

	if( snapshotDecl == NULL || snapshotDecl->GetState() != DS_PARSED )
	{
		ClearSprite( true );
		return;
	}

	defaultSpriteDecl = snapshotDefaultDecl != NULL && snapshotDefaultDecl->GetState() == DS_PARSED ?
		static_cast<const idDeclSprite*>( snapshotDefaultDecl ) : NULL;
	defaultSpriteDeclName = defaultSpriteDecl != NULL ? defaultSpriteDecl->GetName() : "";

	if( !enabled || spriteDecl != snapshotDecl )
	{
		ActivateSprite( static_cast<const idDeclSprite*>( snapshotDecl ) );
	}

	const int frameCount = GetPlaybackFrameCount();
	currentFrame = idMath::ClampInt( 0, Max( 0, frameCount - 1 ), snapshotFrame );
	frameOffset = idMath::ClampInt( 0, Max( 0, frameCount - 1 ), snapshotFrameOffset );
	animationStartTime = snapshotAnimationStartTime;
	pausedElapsedTime = snapshotPausedElapsedTime;
	frameRate = snapshotFrameRate;
	spriteWidth = snapshotWidth > 0.0f ? snapshotWidth : 0.0f;
	spriteHeight = snapshotHeight > 0.0f ? snapshotHeight : 0.0f;
	playbackMode = ( spritePlaybackMode_t )snapshotPlaybackMode;
	facingMode = ( spriteDeclFacingMode_t )snapshotFacingMode;
	frameRateOverridden = snapshotFrameRateOverridden;
	playbackModeOverridden = snapshotPlaybackModeOverridden;
	facingModeOverridden = snapshotFacingModeOverridden;
	playing = snapshotPlaying;
	paused = snapshotPaused && playing;

	ApplyRenderState();
}


void idAnimatedEntity::Event_ClearBillboardSprite()
{
	spriteVisual.ClearSprite( true );
}

void idAnimatedEntity::Event_SetBillboardSpriteAnimationMapping( const char* animationName, const char* spriteDeclName )
{
	if( !spriteVisual.SetAnimationMapping( animationName, spriteDeclName ) )
	{
		gameLocal.Warning( "Entity '%s' could not add billboard animation mapping '%s' -> '%s'",
			name.c_str(), animationName, spriteDeclName );
	}
}

void idAnimatedEntity::Event_ClearBillboardSpriteAnimationMappings()
{
	spriteVisual.ClearAnimationMappings();
}

void idAnimatedEntity::Event_SetBillboardSpriteDecl( const char* declName )
{
	spriteVisual.SetSprite( declName );
}

void idAnimatedEntity::Event_PlayBillboardSprite()
{
	spriteVisual.Play();
}

void idAnimatedEntity::Event_PauseBillboardSprite()
{
	spriteVisual.Pause();
}

void idAnimatedEntity::Event_ResumeBillboardSprite()
{
	spriteVisual.Resume();
}

void idAnimatedEntity::Event_StopBillboardSprite()
{
	spriteVisual.Stop();
}

void idAnimatedEntity::Event_SetBillboardSpriteFrame( int frame )
{
	spriteVisual.SetFrame( frame );
}

void idAnimatedEntity::Event_GetBillboardSpriteFrame()
{
	ReturnFloat( ( float )spriteVisual.GetCurrentFrame() );
}

void idAnimatedEntity::Event_SetBillboardSpriteFrameRate( float framesPerSecond )
{
	spriteVisual.SetFrameRate( framesPerSecond );
}

void idAnimatedEntity::Event_SetBillboardSpritePlayback( const char* mode )
{
	if( !idStr::Icmp( mode, "loop" ) )
	{
		spriteVisual.SetPlaybackMode( SPRITE_PLAYBACK_LOOP );
	}
	else if( !idStr::Icmp( mode, "once" ) )
	{
		spriteVisual.SetPlaybackMode( SPRITE_PLAYBACK_ONCE );
	}
	else if( !idStr::Icmp( mode, "pingpong" ) )
	{
		spriteVisual.SetPlaybackMode( SPRITE_PLAYBACK_PINGPONG );
	}
}

void idAnimatedEntity::Event_SetBillboardSpriteFacing( const char* mode )
{
	if( !idStr::Icmp( mode, "camera" ) )
	{
		spriteVisual.SetFacingMode( SPRITE_DECL_FACING_CAMERA );
	}
	else if( !idStr::Icmp( mode, "upright" ) )
	{
		spriteVisual.SetFacingMode( SPRITE_DECL_FACING_UPRIGHT );
	}
	else if( !idStr::Icmp( mode, "directional" ) )
	{
		spriteVisual.SetFacingMode( SPRITE_DECL_FACING_DIRECTIONAL );
	}
}

void idAnimatedEntity::Event_SetBillboardSpriteSize( float width, float height )
{
	spriteVisual.SetSize( width, height );
}

void idAnimatedEntity::Event_IsBillboardSpritePlaying()
{
	ReturnFloat( spriteVisual.IsPlaying() ? 1.0f : 0.0f );
}
