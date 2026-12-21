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

#ifndef __SPRITEVISUAL_H__
#define __SPRITEVISUAL_H__

#include "../framework/DeclSprite.h"
#include "anim/Anim.h"

class idAnimatedEntity;
class idDict;
class idSaveGame;
class idRestoreGame;

/*
===============================================================================

idSpriteVisual

A reusable billboard visual controller owned by idAnimatedEntity.  Keeping
this at the animated-entity layer lets idActor/idAI/idPlayer and idWeapon
share the same renderer without changing their gameplay inheritance.

The controller changes only the entity's render model.  The native animator
and physics model remain available to AI, damage, joints, IK, prediction,
and weapon code.

===============================================================================
*/
class idSpriteVisual
{
public:
	idSpriteVisual();

	void			Init( idAnimatedEntity* owner );
	bool			ConfigureFromSpawnArgs( const idDict& args, const char* declKey = "sprite" );

	bool			SetSprite( const char* declName );
	bool			SetSprite( const idDeclSprite* decl );
	void			ClearSprite( bool restoreModel = true );
	bool			IsEnabled() const
	{
		return enabled;
	}

	const idDeclSprite* GetSprite() const
	{
		return spriteDecl;
	}

	int			GetCurrentFrame() const
	{
		return currentFrame;
	}

	bool			IsPlaying() const
	{
		return playing && !paused;
	}

	void			Play( bool restart = true );
	void			Pause();
	void			Resume();
	void			Stop();

	void			SetFrame( int frame );
	void			SetFrameRate( float framesPerSecond );
	void			SetPlaybackMode( spritePlaybackMode_t mode );
	void			SetFacingMode( spriteDeclFacingMode_t mode );
	void			SetSize( float width, float height );
	bool			SetShaderParm( int parmnum, float value );
	void			RefreshMaterial();

	// Existing idAnimator calls and idAnimState transitions feed this mapping layer.
	void			SetAnimationState( int channel, const char* stateName );
	void			PlayMappedAnimation( int channel, const char* animationName, bool cycle );
	void			SyncMappedAnimation( int channel, const char* animationName, bool cycle );
	void			ClearMappedAnimation( int channel );
	void			ResetMappedAnimations();
	void			StopMappedAnimation( int channel );
	bool			SetAnimationMapping( const char* animationName, const char* spriteDeclName, int channel = -1 );
	void			ClearAnimationMappings();

	void			Update( int currentTime );
	void			Apply();
	void			UpdateBounds();
	void			SetBaseModelName( const char* modelName );

	void			Save( idSaveGame* savefile ) const;
	void			Restore( idRestoreGame* savefile );
	void			WriteToSnapshot( idBitMsg& msg ) const;
	void			ReadFromSnapshot( const idBitMsg& msg );

private:
	struct spriteAnimationMapping_t
	{
		idStr			name;
		int			channel;	// -1 matches any animator channel
		const idDeclSprite* decl;
	};

	struct spriteAnimationChannel_t
	{
		idStr			stateName;
		idStr			animationName;
		bool			cycle;
	};

	int			GetPlaybackFrameCount() const;
	void		SetRenderFrame( int frame );
	void		UpdateSpriteBounds();
	void		CaptureBaseRenderState();
	void		RestoreBaseRenderState();
	void		ApplyRenderState();
	void		LoadAnimationMappings( const idDict& args, const char* declKey );
	void		AddAnimationMappings( const idDict& args, const char* prefix, bool stateMapping );
	void		AddMapping( idList<spriteAnimationMapping_t>& mappings, const char* keySuffix, const char* declName );
	const idDeclSprite* FindMapping( const idList<spriteAnimationMapping_t>& mappings, const char* name, int channel ) const;
	void		RefreshMappedAnimation();
	void		ActivateSprite( const idDeclSprite* decl );
	void		ResetAnimationChannels();

	idAnimatedEntity*		owner;
	const idDeclSprite*	spriteDecl;
	const idDeclSprite*	defaultSpriteDecl;
	idStr					spriteDeclName;
	idStr					defaultSpriteDeclName;
	idStr					baseModelName;
	idStr					baseCustomShaderName;
	idVec2					baseSpritePivot;
	bool					baseSpritePivotOverride;
	float					baseSpriteShaderParms[4];

	idList<spriteAnimationMapping_t> animationMappings;
	idList<spriteAnimationMapping_t> stateMappings;
	spriteAnimationChannel_t animationChannels[ ANIM_NumAnimChannels ];
	idStr					activeMappedAnimation;
	int					activeMappedChannel;
	bool					activeMappedCycle;
	bool					defaultAutoPlay;

	int					currentFrame;
	int					frameOffset;
	int					animationStartTime;
	int					pausedElapsedTime;

	float					frameRate;
	float					spriteWidth;
	float					spriteHeight;
	spritePlaybackMode_t	playbackMode;
	spriteDeclFacingMode_t	facingMode;
	bool					frameRateOverridden;
	bool					playbackModeOverridden;
	bool					facingModeOverridden;

	bool					enabled;
	bool					playing;
	bool					paused;
};

#endif /* !__SPRITEVISUAL_H__ */
