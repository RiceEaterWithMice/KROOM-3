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
	if( declName[0] == '\0' )
	{
		return false;
	}

	if( !SetSprite( declName ) )
	{
		gameLocal.Warning( "Entity '%s' could not load sprite declaration '%s' from '%s'",
			owner != NULL ? owner->name.c_str() : "<no owner>", declName, declKey );
		return false;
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

	key = va( "%s_startOnSpawn", declKey );
	if( args.GetBool( key, "1" ) )
	{
		Play( false );
	}
	else
	{
		Stop();
	}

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

	if( !enabled )
	{
		const renderEntity_t* render = owner->GetRenderEntity();
		if( render != NULL && render->hModel != NULL &&
			idStr::Icmp( render->hModel->Name(), "_SPRITE" ) != 0 )
		{
			baseModelName = render->hModel->Name();
		}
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
	return true;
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

	if( restoreModel && owner != NULL && baseModelName.Length() > 0 )
	{
		const idStr restoreName = baseModelName;
		baseModelName.Clear();
		owner->SetModel( restoreName.c_str() );
	}
	else if( owner != NULL )
	{
		baseModelName.Clear();
	}

	if( owner != NULL )
	{
		owner->UpdateVisuals();
		owner->ClearPVSAreas();
	}
}

void idSpriteVisual::SetBaseModelName( const char* modelName )
{
	if( enabled && modelName != NULL && modelName[0] != '\0' &&
		idStr::Icmp( modelName, "_SPRITE" ) != 0 )
	{
		baseModelName = modelName;
	}
}

void idSpriteVisual::Apply()
{
	if( !enabled || owner == NULL || spriteDecl == NULL )
	{
		return;
	}

	// Explicitly invoke idEntity::SetModel so the native idAnimator model is
	// not replaced by the special renderer model. AI, player, and weapon code
	// can continue to query joints and update skeletal gameplay state.
	owner->idEntity::SetModel( "_SPRITE" );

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

void idSpriteVisual::UpdateSpriteBounds()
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
	owner->ClearPVSAreas();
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
		Apply();
	}
}

void idSpriteVisual::SetSize( float width, float height )
{
	spriteWidth = width > 0.0f ? width : 0.0f;
	spriteHeight = height > 0.0f ? height : 0.0f;
	if( enabled )
	{
		Apply();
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
