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

#ifndef __SPRITEGAMEPLAY_H__
#define __SPRITEGAMEPLAY_H__

#include "SpriteVisual.h"

/*
===============================================================================

idSpriteAnimationState

A single full-body animation state for sprite actors.  It deliberately has
no animation-channel collection: every state or animation request selects
one complete 2D clip.

===============================================================================
*/
class idSpriteAnimationState
{
public:
	idSpriteAnimationState();
	~idSpriteAnimationState();

	void				Init( idActor* actor, idSpriteVisual* visual, const idDict& args );
	void				Shutdown();
	void				Save( idSaveGame* savefile ) const;
	void				Restore( idRestoreGame* savefile );

	bool				SetState( const char* stateName, int blendFrames );
	void				UpdateState();
	bool				PlayAnimation( const char* animationName, bool cycle );
	bool				PlayIdleAnimation( const char* animationName );
	void				Stop( int blendFrames );
	void				BecomeIdle();
	void				Reset();

	void				Enable( int blendFrames );
	void				Disable();
	bool				Disabled() const;
	bool				IsIdle() const;
	bool				AnimDone( int blendFrames ) const;
	bool				InState( const char* stateName ) const;
	bool				HasAnimation( const char* animationName ) const;
	const char*			GetState() const;
	const char*			GetMappedDeclaration( const char* name, bool stateMapping ) const;
	float				GetAnimationLength( const char* animationName ) const;
	animFlags_t			GetAnimFlags() const;

	void				SetBlendFrames( int frames );
	int					GetBlendFrames() const;
	void				SetAnimationMapping( const char* animationName, const char* spriteDeclName );
	void				SetStateMapping( const char* stateName, const char* spriteDeclName );

private:
	struct spriteAnimationMapping_t
	{
		idStr				name;
		idStr				spriteDecl;
	};

	void				LoadMappings( const idDict& args );
	void				AddMapping( idList<spriteAnimationMapping_t>& mappings, const char* name, const char* spriteDecl );
	const char*			FindMapping( const idList<spriteAnimationMapping_t>& mappings, const char* name ) const;
	bool				SelectDeclaration( const char* declaration, bool cycle, bool useDeclPlayback );

	idActor*				owner;
	idSpriteVisual*		visual;
	idThread*				thread;
	idStr					stateName;
	idStr					animationName;
	idStr					defaultSpriteDecl;
	idList<spriteAnimationMapping_t> animationMappings;
	idList<spriteAnimationMapping_t> stateMappings;
	int					animBlendFrames;
	int					lastAnimBlendFrames;
	bool					disabled;
	bool					idleAnim;
	bool					cycle;
};

/*
===============================================================================

Sprite-specific gameplay entities.

The standard idActor/idAI/idPlayer/idWeapon/idItem classes do not own sprite
state.  Only these specialized subclasses own a visual child and, where
appropriate, a single idSpriteAnimationState.

===============================================================================
*/
class idSpriteActor : public idActor
{
public:
	CLASS_PROTOTYPE( idSpriteActor );

	idSpriteActor();
	virtual					~idSpriteActor();

	virtual void			Spawn();
	void					Save( idSaveGame* savefile ) const;
	void					Restore( idRestoreGame* savefile );

	virtual void			Hide();
	virtual void			Show();
	virtual void			SetModel( const char* modelname );
	virtual void			SetSkin( const idDeclSkin* skin );
	virtual void			SetShaderParm( int parmnum, float value );

	virtual idSpriteAnimationState* GetSpriteAnimationState();

protected:
	idSpriteVisual			spriteVisual;
	idSpriteAnimationState	spriteAnimationState;

	void					InitSpriteVisual();
	void					SyncSpriteVisual();
};

class idSpriteAI : public idAI
{
public:
	CLASS_PROTOTYPE( idSpriteAI );

	idSpriteAI();
	virtual					~idSpriteAI();

	virtual void			Spawn();
	void					Save( idSaveGame* savefile ) const;
	void					Restore( idRestoreGame* savefile );

	virtual void			Hide();
	virtual void			Show();
	virtual void			SetModel( const char* modelname );
	virtual void			SetSkin( const idDeclSkin* skin );
	virtual void			SetShaderParm( int parmnum, float value );

	virtual idSpriteAnimationState* GetSpriteAnimationState();

private:
	idSpriteVisual			spriteVisual;
	idSpriteAnimationState	spriteAnimationState;

	void					InitSpriteVisual();
	void					SyncSpriteVisual();
};

class idSpritePlayer : public idPlayer
{
public:
	CLASS_PROTOTYPE( idSpritePlayer );

	idSpritePlayer();
	virtual					~idSpritePlayer();

	virtual void			Spawn();
	void					Save( idSaveGame* savefile ) const;
	void					Restore( idRestoreGame* savefile );

	virtual void			Hide();
	virtual void			Show();
	virtual void			SetModel( const char* modelname );
	virtual void			SetSkin( const idDeclSkin* skin );
	virtual void			SetShaderParm( int parmnum, float value );

	virtual idSpriteAnimationState* GetSpriteAnimationState();

private:
	idSpriteVisual			spriteVisual;
	idSpriteAnimationState	spriteAnimationState;

	void					InitSpriteVisual();
	void					SyncSpriteVisual();
};

class idSpriteWeapon : public idWeapon
{
public:
	CLASS_PROTOTYPE( idSpriteWeapon );

	idSpriteWeapon();
	virtual					~idSpriteWeapon();

	virtual void			Spawn();
	void					Save( idSaveGame* savefile ) const;
	void					Restore( idRestoreGame* savefile );

	virtual void			GetWeaponDef( const char* objectname, int ammoinclip );
	virtual void			SetModel( const char* modelname );
	virtual void			SetSkin( const idDeclSkin* skin );
	virtual void			SetShaderParm( int parmnum, float value );
	virtual void			HideWeapon();
	virtual void			ShowWeapon();
	virtual void			HideWorldModel();
	virtual void			ShowWorldModel();
	virtual void			PresentWeapon( bool showViewModel );

private:
	idSpriteVisual			viewSpriteVisual;
	idSpriteVisual			worldSpriteVisual;

	void					ConfigureSpriteVisuals();
	void					SyncSpriteVisuals();
};

class idSpriteItem : public idItem
{
public:
	CLASS_PROTOTYPE( idSpriteItem );

	idSpriteItem();
	virtual					~idSpriteItem();

	virtual void			Spawn();
	void					Save( idSaveGame* savefile ) const;
	void					Restore( idRestoreGame* savefile );

	virtual void			Hide();
	virtual void			Show();
	virtual void			SetModel( const char* modelname );
	virtual void			SetSkin( const idDeclSkin* skin );
	virtual void			SetShaderParm( int parmnum, float value );

private:
	idSpriteVisual			spriteVisual;

	void					InitSpriteVisual();
	void					SyncSpriteVisual();
};

#endif /* !__SPRITEGAMEPLAY_H__ */
