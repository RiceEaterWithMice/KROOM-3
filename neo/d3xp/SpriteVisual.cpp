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

bool idSpriteVisual::ConfigureFromSpawnArgs( const idDict& args, const char* declKey )
{
	if( declKey == NULL || declKey[0] == '\0' )
	{
		return false;
	}

	const char* declName = args.GetString( declKey, "" );
	if( declName[0] != '\0' && !SetSprite( declName ) )
	{
		gameLocal.Warning( "Entity '%s' could not load sprite declaration '%s' from '%s'",
			owner != NULL ? owner->name.c_str() : "<no owner>", declName, declKey );
		return false;
	}

	LoadAnimationMappings( args, declKey );
	defaultAutoPlay = args.GetBool( va( "%s_startOnSpawn", declKey ), "1" );

	if( defaultSpriteDecl == NULL && animationMappings.Num() == 0 && stateMappings.Num() == 0 )
	{
		return false;
	}

	if( defaultSpriteDecl != NULL )
	{
		ActivateSprite( defaultSpriteDecl );
	}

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

	if( spriteDecl == decl && enabled )
	{
		return;
	}

	spriteDecl = decl;
	spriteDeclName = decl->GetName();
	currentFrame = 0;
	frameOffset = 0;
	animationStartTime = gameLocal.time;
	pausedElapsedTime = 0;
	frameRate = decl->GetFrameRate();
	playbackMode = decl->GetPlaybackMode();
	facingMode = decl->GetFacingMode();
	spriteWidth = 0.0f;
	spriteHeight = 0.0f;
	enabled = true;
	playing = false;
	paused = false;

	Apply();
}

void idSpriteVisual::ClearSprite( bool restoreModel )
{
	if( !enabled )
	{
		return;
	}

	enabled = false;
	playing = false;
	paused = false;
	spriteDecl = NULL;
	spriteDeclName.Clear();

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

	render->customShader = spriteDecl->GetMaterial();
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
}

void idSpriteVisual::SetFacingMode( spriteDeclFacingMode_t mode )
{
	facingMode = ( mode >= SPRITE_DECL_FACING_CAMERA && mode <= SPRITE_DECL_FACING_DIRECTIONAL ) ?
		mode : SPRITE_DECL_FACING_CAMERA;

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
	savefile->WriteBool( playing );
	savefile->WriteBool( paused );
}

void idSpriteVisual::Restore( idRestoreGame* savefile )
{
	savefile->ReadBool( enabled );
	savefile->ReadString( spriteDeclName );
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

	savefile->ReadBool( playing );
	savefile->ReadBool( paused );

	spriteDecl = NULL;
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
	if( declIndex >= 0 && declIndex < declManager->GetNumDecls( DECL_SPRITE ) )
	{
		snapshotDecl = declManager->DeclByIndex( DECL_SPRITE, declIndex );
	}

	if( snapshotDecl == NULL || snapshotDecl->GetState() != DS_PARSED )
	{
		ClearSprite( true );
		return;
	}

	if( !enabled || spriteDecl != snapshotDecl )
	{
		if( !SetSprite( static_cast<const idDeclSprite*>( snapshotDecl ) ) )
		{
			ClearSprite( true );
			return;
		}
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
	playing = snapshotPlaying;
	paused = snapshotPaused && playing;

	ApplyRenderState();
}


void idAnimatedEntity::Event_ClearBillboardSprite()
{
	spriteVisual.ClearSprite( true );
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
