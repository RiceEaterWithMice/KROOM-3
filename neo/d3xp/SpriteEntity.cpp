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

If you have questions concerning the license or the applicable additional terms, you may contact in writing id Software LLC, c/o ZeniMax Media Inc., Suite 120, Rockville, Maryland 20850 USA.

===========================================================================
*/

#include "precompiled.h"
#pragma hdrstop

#include "Game_local.h"


const idEventDef EV_Sprite_SetDecl( "setSpriteDecl", "s" );
const idEventDef EV_Sprite_Play( "playSprite" );
const idEventDef EV_Sprite_Pause( "pauseSprite" );
const idEventDef EV_Sprite_Resume( "resumeSprite" );
const idEventDef EV_Sprite_Stop( "stopSprite" );
const idEventDef EV_Sprite_SetFrame( "setSpriteFrame", "d" );
const idEventDef EV_Sprite_GetFrame( "getSpriteFrame", NULL, 'f' );
const idEventDef EV_Sprite_SetFrameRate( "setSpriteFrameRate", "f" );
const idEventDef EV_Sprite_SetPlayback( "setSpritePlayback", "s" );
const idEventDef EV_Sprite_SetFacing( "setSpriteFacing", "s" );
const idEventDef EV_Sprite_SetSize( "setSpriteSize", "ff" );
const idEventDef EV_Sprite_IsPlaying( "isSpritePlaying", NULL, 'f' );

CLASS_DECLARATION( idEntity, idSpriteEntity )
EVENT( EV_Sprite_SetDecl,          idSpriteEntity::Event_SetSpriteDecl )
EVENT( EV_Sprite_Play,             idSpriteEntity::Event_PlaySprite )
EVENT( EV_Sprite_Pause,            idSpriteEntity::Event_PauseSprite )
EVENT( EV_Sprite_Resume,           idSpriteEntity::Event_ResumeSprite )
EVENT( EV_Sprite_Stop,             idSpriteEntity::Event_StopSprite )
EVENT( EV_Sprite_SetFrame,         idSpriteEntity::Event_SetSpriteFrame )
EVENT( EV_Sprite_GetFrame,         idSpriteEntity::Event_GetSpriteFrame )
EVENT( EV_Sprite_SetFrameRate,     idSpriteEntity::Event_SetSpriteFrameRate )
EVENT( EV_Sprite_SetPlayback,      idSpriteEntity::Event_SetSpritePlayback )
EVENT( EV_Sprite_SetFacing,        idSpriteEntity::Event_SetSpriteFacing )
EVENT( EV_Sprite_SetSize,          idSpriteEntity::Event_SetSpriteSize )
EVENT( EV_Sprite_IsPlaying,        idSpriteEntity::Event_IsSpritePlaying )
END_CLASS

idSpriteEntity::idSpriteEntity()
{
	spriteDecl = NULL;
	currentFrame = 0;
	frameOffset = 0;
	animationStartTime = 0;
	pausedElapsedTime = 0;
	frameRate = 0.0f;
	playbackMode = SPRITE_PLAYBACK_LOOP;
	facingMode = SPRITE_DECL_FACING_CAMERA;
	playing = false;
	paused = false;
}

idSpriteEntity::~idSpriteEntity()
{
	if( thinkFlags & TH_THINK )
	{
		BecomeInactive( TH_THINK );
	}
}

void idSpriteEntity::Spawn()
{
	idEntity::Spawn();

	idStr declName;
	if( !spawnArgs.GetString( "sprite", "", declName ) || declName.Length() == 0 )
	{
		gameLocal.Warning( "idSpriteEntity '%s' requires a 'sprite' declaration", name.c_str() );
		Hide();
		return;
	}

	if( !SetSprite( declName.c_str() ) )
	{
		gameLocal.Warning( "idSpriteEntity '%s' could not load sprite declaration '%s'", name.c_str(), declName.c_str() );
		Hide();
		return;
	}

	if( spawnArgs.FindKey( "frameRate" ) != NULL )
	{
		SetFrameRate( spawnArgs.GetFloat( "frameRate", "0" ) );
	}

	idStr modeName;
	if( spawnArgs.GetString( "playback", "", modeName ) )
	{
		if( !modeName.Icmp( "loop" ) )
		{
			SetPlaybackMode( SPRITE_PLAYBACK_LOOP );
		}
		else if( !modeName.Icmp( "once" ) )
		{
			SetPlaybackMode( SPRITE_PLAYBACK_ONCE );
		}
		else if( !modeName.Icmp( "pingpong" ) )
		{
			SetPlaybackMode( SPRITE_PLAYBACK_PINGPONG );
		}
		else
		{
			gameLocal.Warning( "idSpriteEntity '%s' has unknown playback mode '%s'", name.c_str(), modeName.c_str() );
		}
	}

	if( spawnArgs.GetString( "facing", "", modeName ) )
	{
		if( !modeName.Icmp( "camera" ) )
		{
			SetFacingMode( SPRITE_DECL_FACING_CAMERA );
		}
		else if( !modeName.Icmp( "upright" ) )
		{
			SetFacingMode( SPRITE_DECL_FACING_UPRIGHT );
		}
		else if( !modeName.Icmp( "directional" ) )
		{
			SetFacingMode( SPRITE_DECL_FACING_DIRECTIONAL );
		}
		else
		{
			gameLocal.Warning( "idSpriteEntity '%s' has unknown facing mode '%s'", name.c_str(), modeName.c_str() );
		}
	}

	const float width = spawnArgs.GetFloat( "width", "0" );
	const float height = spawnArgs.GetFloat( "height", "0" );
	if( width > 0.0f || height > 0.0f )
	{
		SetSpriteSize( width, height );
	}

	SetFrame( spawnArgs.GetInt( "startFrame", "0" ) );
	if( spawnArgs.GetBool( "startOnSpawn", "1" ) )
	{
		Play( false );
	}
}

void idSpriteEntity::Save( idSaveGame* savefile ) const
{
	idEntity::Save( savefile );

	savefile->WriteString( spriteDeclName );
	savefile->WriteInt( currentFrame );
	savefile->WriteInt( frameOffset );
	savefile->WriteInt( animationStartTime );
	savefile->WriteInt( pausedElapsedTime );
	savefile->WriteFloat( frameRate );
	savefile->WriteInt( ( int )playbackMode );
	savefile->WriteInt( ( int )facingMode );
	savefile->WriteBool( playing );
	savefile->WriteBool( paused );
}

void idSpriteEntity::Restore( idRestoreGame* savefile )
{
	idEntity::Restore( savefile );

	savefile->ReadString( spriteDeclName );
	savefile->ReadInt( currentFrame );
	savefile->ReadInt( frameOffset );
	savefile->ReadInt( animationStartTime );
	savefile->ReadInt( pausedElapsedTime );
	savefile->ReadFloat( frameRate );

	int mode;
	savefile->ReadInt( mode );
	playbackMode = ( mode >= SPRITE_PLAYBACK_LOOP && mode <= SPRITE_PLAYBACK_PINGPONG ) ?
		( spritePlaybackMode_t )mode : SPRITE_PLAYBACK_LOOP;

	savefile->ReadInt( mode );
	facingMode = ( mode >= SPRITE_DECL_FACING_CAMERA && mode <= SPRITE_DECL_FACING_DIRECTIONAL ) ?
		( spriteDeclFacingMode_t )mode : SPRITE_DECL_FACING_CAMERA;

	savefile->ReadBool( playing );
	savefile->ReadBool( paused );

	const idDecl* decl = NULL;
	if( spriteDeclName.Length() > 0 )
	{
		decl = declManager->FindType( DECL_SPRITE, spriteDeclName.c_str(), false );
	}

	if( decl == NULL || decl->GetState() != DS_PARSED )
	{
		spriteDecl = NULL;
		playing = false;
		paused = false;
		BecomeInactive( TH_THINK );
		Hide();
		return;
	}

	spriteDecl = static_cast<const idDeclSprite*>( decl );
	renderEntity_t* render = GetRenderEntity();
	if( render == NULL )
	{
		playing = false;
		paused = false;
		return;
	}

	render->customShader = spriteDecl->GetMaterial();
	render->spritePivot = spriteDecl->GetPivot();
	render->spritePivotOverride = spriteDecl->HasPivotOverride();
	render->shaderParms[ SHADERPARM_SPRITE_FACING ] = ( float )facingMode;

	if( render->hModel == NULL || idStr::Icmp( render->hModel->Name(), "_SPRITE" ) != 0 )
	{
		SetModel( "_SPRITE" );
	}
	else
	{
		UpdateSpriteBounds();
		UpdateVisuals();
	}

	SetRenderFrame( currentFrame );

	if( playing && !paused && frameRate > 0.0f && GetPlaybackFrameCount() > 1 )
	{
		BecomeActive( TH_THINK );
	}
}

void idSpriteEntity::Think()
{
	UpdateAnimationFrame( gameLocal.time );
	idEntity::Think();
}

void idSpriteEntity::ClientThink( const int curTime, const float fraction, const bool predict )
{
	UpdateAnimationFrame( curTime );
	idEntity::ClientThink( curTime, fraction, predict );
}

void idSpriteEntity::ClientPredictionThink()
{
	UpdateAnimationFrame( gameLocal.time );
	idEntity::ClientPredictionThink();
}

bool idSpriteEntity::SetSprite( const char* declName )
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

bool idSpriteEntity::SetSprite( const idDeclSprite* decl )
{
	if( decl == NULL || decl->GetState() != DS_PARSED || GetRenderEntity() == NULL )
	{
		return false;
	}

	BecomeInactive( TH_THINK );

	spriteDecl = decl;
	spriteDeclName = decl->GetName();
	currentFrame = 0;
	frameOffset = 0;
	animationStartTime = gameLocal.time;
	pausedElapsedTime = 0;
	frameRate = decl->GetFrameRate();
	playbackMode = decl->GetPlaybackMode();
	facingMode = decl->GetFacingMode();
	playing = false;
	paused = false;

	renderEntity_t* render = GetRenderEntity();
	render->customShader = decl->GetMaterial();
	render->spritePivot = decl->GetPivot();
	render->spritePivotOverride = decl->HasPivotOverride();
	render->shaderParms[ SHADERPARM_SPRITE_FRAME ] = 0.0f;
	render->shaderParms[ SHADERPARM_SPRITE_FACING ] = ( float )facingMode;

	SetModel( "_SPRITE" );
	UpdateSpriteBounds();
	UpdateVisuals();
	return true;
}

bool idSpriteEntity::GetAnchorPosition( const char* name, idVec2& position ) const
{
	return spriteDecl != NULL && spriteDecl->GetAnchorPosition( name, currentFrame, position );
}

/*
=================
idSpriteEntity::GetSpriteWorldSize
=================
*/
void idSpriteEntity::GetSpriteWorldSize( float& width, float& height ) const
{
	width = 16.0f;
	height = 16.0f;

	const idMaterial* material = spriteDecl ? spriteDecl->GetMaterial() : NULL;
	if( material != NULL )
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

	const renderEntity_t* render = const_cast<idSpriteEntity*>( this )->GetRenderEntity();
	if( render != NULL )
	{
		const float explicitWidth = render->shaderParms[ SHADERPARM_SPRITE_WIDTH ];
		const float explicitHeight = render->shaderParms[ SHADERPARM_SPRITE_HEIGHT ];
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
}

/*
=================
idSpriteEntity::GetPlaybackFrameCount
=================
*/
int idSpriteEntity::GetPlaybackFrameCount() const
{
	if( spriteDecl == NULL )
	{
		return 1;
	}

	const int authoredFrameCount = spriteDecl->GetDeclaredFrameCount();
	if( authoredFrameCount > 0 )
	{
		return ( facingMode == SPRITE_DECL_FACING_DIRECTIONAL ) ?
			Min( authoredFrameCount, Max( 1, spriteDecl->GetAtlasColumns() ) ) : authoredFrameCount;
	}

	if( facingMode == SPRITE_DECL_FACING_DIRECTIONAL )
	{
		return Max( 1, spriteDecl->GetAtlasColumns() );
	}

	return Max( 1, spriteDecl->GetAtlasColumns() * spriteDecl->GetAtlasRows() );
}

void idSpriteEntity::SetRenderFrame( int frame )
{
	renderEntity_t* render = GetRenderEntity();
	if( render == NULL )
	{
		return;
	}

	const int frameCount = GetPlaybackFrameCount();
	currentFrame = idMath::ClampInt( 0, Max( 0, frameCount - 1 ), frame );

	if( render->shaderParms[ SHADERPARM_SPRITE_FRAME ] != ( float )currentFrame )
	{
		render->shaderParms[ SHADERPARM_SPRITE_FRAME ] = ( float )currentFrame;
		UpdateVisuals();
	}
}

void idSpriteEntity::SetFrame( int frame )
{
	SetRenderFrame( frame );
	frameOffset = currentFrame;
	animationStartTime = gameLocal.time;
	pausedElapsedTime = 0;

	if( playing && !paused )
	{
		if( frameRate > 0.0f && GetPlaybackFrameCount() > 1 )
		{
			BecomeActive( TH_THINK );
		}
		else
		{
			BecomeInactive( TH_THINK );
		}
	}
}

void idSpriteEntity::SetFrameRate( float framesPerSecond )
{
	frameRate = ( framesPerSecond >= 0.0f && framesPerSecond <= 10000.0f ) ? framesPerSecond : 0.0f;

	if( playing )
	{
		// Rebase playback at the current frame so a rate change while paused
		// does not reinterpret elapsed time using the new frame rate.
		frameOffset = currentFrame;
		animationStartTime = gameLocal.time;
		pausedElapsedTime = 0;

		if( !paused && frameRate > 0.0f && GetPlaybackFrameCount() > 1 )
		{
			BecomeActive( TH_THINK );
		}
		else
		{
			BecomeInactive( TH_THINK );
		}
	}
}

void idSpriteEntity::SetPlaybackMode( spritePlaybackMode_t mode )
{
	playbackMode = ( mode >= SPRITE_PLAYBACK_LOOP && mode <= SPRITE_PLAYBACK_PINGPONG ) ?
		mode : SPRITE_PLAYBACK_LOOP;
}

void idSpriteEntity::SetFacingMode( spriteDeclFacingMode_t mode )
{
	facingMode = ( mode >= SPRITE_DECL_FACING_CAMERA && mode <= SPRITE_DECL_FACING_DIRECTIONAL ) ?
		mode : SPRITE_DECL_FACING_CAMERA;

	renderEntity_t* render = GetRenderEntity();
	if( render != NULL )
	{
		render->shaderParms[ SHADERPARM_SPRITE_FACING ] = ( float )facingMode;
		SetFrame( currentFrame );
		UpdateVisuals();
	}
}

void idSpriteEntity::SetSpriteSize( float width, float height )
{
	renderEntity_t* render = GetRenderEntity();
	if( render == NULL )
	{
		return;
	}

	render->shaderParms[ SHADERPARM_SPRITE_WIDTH ] = ( width > 0.0f ) ? width : 0.0f;
	render->shaderParms[ SHADERPARM_SPRITE_HEIGHT ] = ( height > 0.0f ) ? height : 0.0f;
	UpdateSpriteBounds();
	UpdateVisuals();
}

void idSpriteEntity::UpdateSpriteBounds()
{
	renderEntity_t* render = GetRenderEntity();
	if( render == NULL || render->hModel == NULL )
	{
		return;
	}

	render->bounds = render->hModel->Bounds( render );
	ClearPVSAreas();
}

void idSpriteEntity::Play( bool restart )
{
	if( restart )
	{
		SetRenderFrame( 0 );
	}

	frameOffset = currentFrame;
	animationStartTime = gameLocal.time;
	pausedElapsedTime = 0;
	playing = true;
	paused = false;

	if( frameRate > 0.0f && GetPlaybackFrameCount() > 1 )
	{
		BecomeActive( TH_THINK );
	}
	else
	{
		BecomeInactive( TH_THINK );
	}
}

void idSpriteEntity::Pause()
{
	if( !playing || paused )
	{
		return;
	}

	pausedElapsedTime = Max( 0, gameLocal.time - animationStartTime );
	paused = true;
	BecomeInactive( TH_THINK );
}

void idSpriteEntity::Resume()
{
	if( !playing || !paused )
	{
		return;
	}

	animationStartTime = gameLocal.time - pausedElapsedTime;
	paused = false;

	if( frameRate > 0.0f && GetPlaybackFrameCount() > 1 )
	{
		BecomeActive( TH_THINK );
	}
}

void idSpriteEntity::Stop()
{
	playing = false;
	paused = false;
	pausedElapsedTime = 0;
	frameOffset = 0;
	animationStartTime = gameLocal.time;
	BecomeInactive( TH_THINK );
	SetRenderFrame( 0 );
}

void idSpriteEntity::UpdateAnimationFrame( const int currentTime )
{
	if( !playing || paused || frameRate <= 0.0f )
	{
		BecomeInactive( TH_THINK );
		return;
	}

	const int frameCount = GetPlaybackFrameCount();
	if( frameCount <= 1 )
	{
		BecomeInactive( TH_THINK );
		return;
	}

	const int elapsedMsec = Max( 0, currentTime - animationStartTime );
	const double elapsedFrames = ( double )elapsedMsec * ( double )frameRate / 1000.0;
	int frame = frameOffset;

	if( playbackMode == SPRITE_PLAYBACK_ONCE )
	{
		const int framesRemaining = Max( 0, frameCount - 1 - frameOffset );
		if( elapsedFrames >= ( double )framesRemaining )
		{
			frame = frameCount - 1;
			playing = false;
			BecomeInactive( TH_THINK );
		}
		else
		{
			frame += ( int )elapsedFrames;
		}
	}
	else if( playbackMode == SPRITE_PLAYBACK_PINGPONG )
	{
		const int cycleLength = frameCount * 2 - 2;
		const int steps = ( int )fmod( elapsedFrames, ( double )cycleLength );
		const int phase = ( frameOffset + steps ) % cycleLength;
		frame = ( phase < frameCount ) ? phase : cycleLength - phase;
	}
	else
	{
		const int steps = ( int )fmod( elapsedFrames, ( double )frameCount );
		frame = ( frameOffset + steps ) % frameCount;
	}

	SetRenderFrame( frame );
}

/*
=================
idSpriteEntity::WriteToSnapshot
=================
*/
void idSpriteEntity::WriteToSnapshot( idBitMsg& msg ) const
{
	idEntity::WriteToSnapshot( msg );

	// The default idEntity snapshot is empty, so include the static physics
	// transform and binding state for network-synchronized sprite entities.
	GetPhysics()->WriteToSnapshot( msg );
	WriteBindToSnapshot( msg );

	msg.WriteLong( spriteDecl != NULL ?
		gameLocal.ServerRemapDecl( -1, DECL_SPRITE, spriteDecl->Index() ) : -1 );
	msg.WriteLong( currentFrame );
	msg.WriteLong( frameOffset );
	msg.WriteFloat( frameRate );
	msg.WriteBits( ( int )playbackMode, 2 );
	msg.WriteBits( ( int )facingMode, 2 );
	msg.WriteBits( playing ? 1 : 0, 1 );
	msg.WriteBits( paused ? 1 : 0, 1 );

	// animationStartTime uses the server game-time clock. ClientThink receives
	// that same clock (serverGameMs), so clients can calculate the same frame.
	msg.WriteLong( animationStartTime );
	msg.WriteLong( pausedElapsedTime );

	const renderEntity_t* render = static_cast<const renderEntity_t*>( renderEntity );
	msg.WriteFloat( render != NULL ? render->shaderParms[ SHADERPARM_SPRITE_WIDTH ] : 0.0f );
	msg.WriteFloat( render != NULL ? render->shaderParms[ SHADERPARM_SPRITE_HEIGHT ] : 0.0f );
	msg.WriteBits( IsHidden() ? 1 : 0, 1 );
}

/*
=================
idSpriteEntity::ReadFromSnapshot
=================
*/
void idSpriteEntity::ReadFromSnapshot( const idBitMsg& msg )
{
	idEntity::ReadFromSnapshot( msg );

	GetPhysics()->ReadFromSnapshot( msg );
	ReadBindFromSnapshot( msg );

	const int declIndex = gameLocal.ClientRemapDecl( DECL_SPRITE, msg.ReadLong() );
	const int snapshotFrame = msg.ReadLong();
	const int snapshotFrameOffset = msg.ReadLong();
	float snapshotFrameRate = msg.ReadFloat();
	int snapshotPlaybackMode = msg.ReadBits( 2 );
	int snapshotFacingMode = msg.ReadBits( 2 );
	const bool snapshotPlaying = msg.ReadBits( 1 ) != 0;
	const bool snapshotPaused = msg.ReadBits( 1 ) != 0;
	const int snapshotAnimationStartTime = msg.ReadLong();
	const int snapshotPausedElapsedTime = Max( 0, msg.ReadLong() );
	const float snapshotWidth = msg.ReadFloat();
	const float snapshotHeight = msg.ReadFloat();
	const bool snapshotHidden = msg.ReadBits( 1 ) != 0;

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

	spriteDecl = ( snapshotDecl != NULL && snapshotDecl->GetState() == DS_PARSED ) ?
		static_cast<const idDeclSprite*>( snapshotDecl ) : NULL;
	spriteDeclName = spriteDecl != NULL ? spriteDecl->GetName() : "";

	currentFrame = Max( 0, snapshotFrame );
	frameOffset = Max( 0, snapshotFrameOffset );
	frameRate = snapshotFrameRate;
	playbackMode = ( spritePlaybackMode_t )snapshotPlaybackMode;
	facingMode = ( spriteDeclFacingMode_t )snapshotFacingMode;
	playing = snapshotPlaying && spriteDecl != NULL;
	paused = snapshotPaused && playing;
	pausedElapsedTime = snapshotPausedElapsedTime;
	animationStartTime = snapshotAnimationStartTime;

	BecomeInactive( TH_THINK );
	if( playing && !paused && frameRate > 0.0f && GetPlaybackFrameCount() > 1 )
	{
		// Keep this entity on the client's active list so ClientThink advances
		// the animation between snapshots using synchronized server time.
		BecomeActive( TH_THINK );
	}

	renderEntity_t* render = GetRenderEntity();
	if( render != NULL )
	{
		if( spriteDecl != NULL )
		{
			render->customShader = spriteDecl->GetMaterial();
			render->spritePivot = spriteDecl->GetPivot();
			render->spritePivotOverride = spriteDecl->HasPivotOverride();

			if( render->hModel == NULL || idStr::Icmp( render->hModel->Name(), "_SPRITE" ) != 0 )
			{
				SetModel( "_SPRITE" );
			}
		}
		else
		{
			render->customShader = NULL;
			render->spritePivot.Set( 0.5f, 0.5f );
			render->spritePivotOverride = false;
		}

		render->shaderParms[ SHADERPARM_SPRITE_WIDTH ] = Max( 0.0f, snapshotWidth );
		render->shaderParms[ SHADERPARM_SPRITE_HEIGHT ] = Max( 0.0f, snapshotHeight );
		render->shaderParms[ SHADERPARM_SPRITE_FACING ] = ( float )facingMode;

		if( snapshotHidden != IsHidden() )
		{
			if( snapshotHidden )
			{
				Hide();
			}
			else
			{
				Show();
			}
		}

		if( spriteDecl != NULL )
		{
			currentFrame = idMath::ClampInt( 0, Max( 0, GetPlaybackFrameCount() - 1 ), currentFrame );
			frameOffset = idMath::ClampInt( 0, Max( 0, GetPlaybackFrameCount() - 1 ), frameOffset );
			render->shaderParms[ SHADERPARM_SPRITE_FRAME ] = ( float )currentFrame;
			UpdateSpriteBounds();
		}
		UpdateVisuals();
	}
}

/*
===============================================================================

	DoomScript events

===============================================================================
*/

void idSpriteEntity::Event_SetSpriteDecl( const char* declName )
{
	if( !SetSprite( declName ) )
	{
		gameLocal.Warning( "idSpriteEntity '%s' could not set sprite declaration '%s'", name.c_str(), declName );
	}
}

void idSpriteEntity::Event_PlaySprite()
{
	Play( true );
}

void idSpriteEntity::Event_PauseSprite()
{
	Pause();
}

void idSpriteEntity::Event_ResumeSprite()
{
	Resume();
}

void idSpriteEntity::Event_StopSprite()
{
	Stop();
}

void idSpriteEntity::Event_SetSpriteFrame( int frame )
{
	SetFrame( frame );
}

void idSpriteEntity::Event_GetSpriteFrame()
{
	idThread::ReturnFloat( ( float )GetCurrentFrame() );
}

void idSpriteEntity::Event_SetSpriteFrameRate( float framesPerSecond )
{
	SetFrameRate( framesPerSecond );
}

void idSpriteEntity::Event_SetSpritePlayback( const char* mode )
{
	if( !idStr::Icmp( mode, "loop" ) )
	{
		SetPlaybackMode( SPRITE_PLAYBACK_LOOP );
	}
	else if( !idStr::Icmp( mode, "once" ) )
	{
		SetPlaybackMode( SPRITE_PLAYBACK_ONCE );
	}
	else if( !idStr::Icmp( mode, "pingpong" ) )
	{
		SetPlaybackMode( SPRITE_PLAYBACK_PINGPONG );
	}
	else
	{
		gameLocal.Warning( "idSpriteEntity '%s' received unknown playback mode '%s'", name.c_str(), mode );
	}
}

void idSpriteEntity::Event_SetSpriteFacing( const char* mode )
{
	if( !idStr::Icmp( mode, "camera" ) )
	{
		SetFacingMode( SPRITE_DECL_FACING_CAMERA );
	}
	else if( !idStr::Icmp( mode, "upright" ) )
	{
		SetFacingMode( SPRITE_DECL_FACING_UPRIGHT );
	}
	else if( !idStr::Icmp( mode, "directional" ) )
	{
		SetFacingMode( SPRITE_DECL_FACING_DIRECTIONAL );
	}
	else
	{
		gameLocal.Warning( "idSpriteEntity '%s' received unknown facing mode '%s'", name.c_str(), mode );
	}
}

void idSpriteEntity::Event_SetSpriteSize( float width, float height )
{
	SetSpriteSize( width, height );
}

void idSpriteEntity::Event_IsSpritePlaying()
{
	idThread::ReturnFloat( IsPlaying() ? 1.0f : 0.0f );
}
