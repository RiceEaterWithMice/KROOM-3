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

#ifndef __SPRITEENTITY_H__
#define __SPRITEENTITY_H__

#include "Entity.h"
#include "../framework/DeclSprite.h"

/*
===============================================================================

	idSpriteEntity

	Runtime entity for a material-driven billboard sprite.

	Spawn arguments:
	 sprite       required idDeclSprite name
	 width        optional world-space width override
	 height       optional world-space height override
	 startFrame   initial animation frame (default 0)
	 startOnSpawn begin playback automatically (default 1)
	 frameRate    optional frames-per-second override
	 playback     optional loop, once, or pingpong override
	 facing       optional camera, upright, or directional override

===============================================================================
*/

class idSpriteEntity : public idEntity
{
public:
	CLASS_PROTOTYPE( idSpriteEntity );

	idSpriteEntity();
	~idSpriteEntity();

	void					Spawn();
	void					Save( idSaveGame* savefile ) const;
	void					Restore( idRestoreGame* savefile );
	void					Think();
	virtual void			ClientThink( const int curTime, const float fraction, const bool predict );
	virtual void			ClientPredictionThink();
	virtual void			WriteToSnapshot( idBitMsg& msg ) const;
	virtual void			ReadFromSnapshot( const idBitMsg& msg );

	bool					SetSprite( const char* declName );
	bool					SetSprite( const idDeclSprite* decl );
	bool					GetAnchorPosition( const char* name, idVec2& position ) const;
	void					GetSpriteWorldSize( float& width, float& height ) const;
	const idDeclSprite*	GetSprite() const
	{
		return spriteDecl;
	}

	void					Play( bool restart = true );
	void					Pause();
	void					Resume();
	void					Stop();

	void					SetFrame( int frame );
	void					SetFrameRate( float framesPerSecond );
	void					SetPlaybackMode( spritePlaybackMode_t mode );
	void					SetFacingMode( spriteDeclFacingMode_t mode );
	spriteDeclFacingMode_t	GetFacingMode() const { return facingMode; }
	void					SetSpriteSize( float width, float height );

	int					GetCurrentFrame() const
	{
		return currentFrame;
	}

	bool					IsPlaying() const
	{
		return playing && !paused;
	}

private:
	int					GetPlaybackFrameCount() const;
	void					SetRenderFrame( int frame );
	void					UpdateAnimationFrame( const int currentTime );
	void					UpdateSpriteBounds();

	void					Event_SetSpriteDecl( const char* declName );
	void					Event_PlaySprite();
	void					Event_PauseSprite();
	void					Event_ResumeSprite();
	void					Event_StopSprite();
	void					Event_SetSpriteFrame( int frame );
	void					Event_GetSpriteFrame();
	void					Event_SetSpriteFrameRate( float framesPerSecond );
	void					Event_SetSpritePlayback( const char* mode );
	void					Event_SetSpriteFacing( const char* mode );
	void					Event_SetSpriteSize( float width, float height );
	void					Event_IsSpritePlaying();

	const idDeclSprite*	spriteDecl;
	idStr					spriteDeclName;

	int					currentFrame;
	int					frameOffset;
	int					animationStartTime;
	int					pausedElapsedTime;

	float					frameRate;
	spritePlaybackMode_t	playbackMode;
	spriteDeclFacingMode_t	facingMode;

	bool					playing;
	bool					paused;
};

#endif /* !__SPRITEENTITY_H__ */
