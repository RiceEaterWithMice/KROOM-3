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

#include "Actor.h"
#include "ai/AI.h"
#include "Player.h"
#include "Weapon.h"
#include "Item.h"
#include "SpriteVisual.h"

/*
===============================================================================

idSpriteAnimationState

A single full-body animation state for sprite actors.  It deliberately has
no animation-channel collection: every state or animation request selects
one complete 2D clip.

===============================================================================
*/
class idSpriteAnimationState : public idActorAnimationState
{
public:
	idSpriteAnimationState();
	~idSpriteAnimationState();

	void				Init( idActor* actor, idSpriteVisual* visual, const idDict& args );
	void				Shutdown();
	void				RefreshVisual();
	void				SetVisual( idActor* actor, idSpriteVisual* visual );
	void				Save( idSaveGame* savefile ) const;
	void				Restore( idRestoreGame* savefile );

	bool				SetState( const char* stateName, int blendFrames ) override;
	void				UpdateState() override;
	bool				PlayAnimation( const char* animationName, bool cycle ) override;
	bool				PlayIdleAnimation( const char* animationName ) override;
	void				Stop( int blendFrames ) override;
	void				BecomeIdle() override;
	void				Reset() override;

	void				Enable( int blendFrames ) override;
	void				Disable() override;
	bool				Disabled() const override;
	bool				IsIdle() const override;
	bool				AnimDone( int blendFrames ) const override;
	bool				InState( const char* stateName ) const override;
	bool				HasAnimation( const char* animationName ) const override;
	const char*			GetState() const override;
	const char*			GetMappedDeclaration( const char* name, bool stateMapping ) const override;
	float				GetAnimationLength( const char* animationName ) const override;
	animFlags_t			GetAnimFlags() const override;

	void				SetBlendFrames( int frames ) override;
	int					GetBlendFrames() const override;
	void				SetAnimationMapping( const char* animationName, const char* spriteDeclName );
	void				ClearMappings();
	void				SetStateMapping( const char* stateName, const char* spriteDeclName );
	jointHandle_t		GetJointHandle( const char* jointname ) override;
	const char*			GetJointName( jointHandle_t jointHandle ) const override;
	bool				GetJointWorldTransform( jointHandle_t jointHandle, int currentTime, idVec3& origin, idMat3& axis ) override;
	int					GetDamageLocation( const idVec3& point, int fallbackLocation ) override;
	int					GetDamageForLocation( int damage, int location ) const override;
	const char*			GetDamageGroup( int location ) const override;
	void				SetDamageGroupScale( const char* groupName, float scale ) override;
	void				SetDamageGroupScaleAll( float scale ) override;
	float				GetDamageGroupScale( const char* groupName ) const override;

private:
	struct spriteAnimationMapping_t
	{
		idStr				name;
		idStr				spriteDecl;
	};

	void				LoadMappings( const idDict& args );
	void				RegisterDamageZonesForDeclaration( const char* declarationName );
	void				AddMapping( idList<spriteAnimationMapping_t>& mappings, const char* name, const char* spriteDecl );
	const char*			FindMapping( const idList<spriteAnimationMapping_t>& mappings, const char* name ) const;
	int					FindDamageZoneHandle( const char* name );
	bool				SelectDeclaration( const char* declaration, bool cycle, bool useDeclPlayback );

	idActor*				owner;
	idSpriteVisual*		visual;
	idThread*				thread;
	idStr					stateName;
	idStr					animationName;
	idStr					defaultSpriteDecl;
	idList<spriteAnimationMapping_t> animationMappings;
	idList<spriteAnimationMapping_t> stateMappings;
	idList<idStr>		jointNames;
	idList<idStr>		damageZoneNames;
	idList<float>		damageZoneScales;
	float				defaultDamageScale;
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
	virtual void			Present();
	virtual void			SetModel( const char* modelname );
	idSpriteEntity*		GetBillboardSprite() const { return spriteVisual.GetEntity(); }
	void				ClearBillboardSprite();
	void				SetBillboardSpriteAnimationMapping( const char* animationName, const char* spriteDeclName );
	void				SetBillboardSpriteStateMapping( const char* stateName, const char* spriteDeclName );
	void				ClearBillboardSpriteAnimationMappings();
	virtual void			SetSkin( const idDeclSkin* skin );
	virtual void			SetShaderParm( int parmnum, float value );
	virtual void			SetColor( float red, float green, float blue );
	virtual void			SetColor( const idVec3& color );
	virtual void			SetColor( const idVec4& color );

	virtual idActorAnimationState* GetAnimationStateAdapter();
	virtual bool			UsesSkeletalAnimationChannels() const;

protected:
	idSpriteVisual			spriteVisual;
	idSpriteAnimationState	spriteAnimationState;

	void					InitSpriteVisual();
	void					SyncSpriteVisual();
	void				Event_GetBillboardSprite();
	void				Event_ClearBillboardSprite();
	void				Event_SetBillboardSpriteAnimationMapping( const char* animationName, const char* spriteDeclName );
	void				Event_SetBillboardSpriteStateMapping( const char* stateName, const char* spriteDeclName );
	void				Event_ClearBillboardSpriteAnimationMappings();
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
	virtual void			Present();
	virtual void			SetModel( const char* modelname );
	idSpriteEntity*		GetBillboardSprite() const { return spriteVisual.GetEntity(); }
	void				ClearBillboardSprite();
	void				SetBillboardSpriteAnimationMapping( const char* animationName, const char* spriteDeclName );
	void				SetBillboardSpriteStateMapping( const char* stateName, const char* spriteDeclName );
	void				ClearBillboardSpriteAnimationMappings();
	virtual void			SetSkin( const idDeclSkin* skin );
	virtual void			SetShaderParm( int parmnum, float value );
	virtual void			SetColor( float red, float green, float blue );
	virtual void			SetColor( const idVec3& color );
	virtual void			SetColor( const idVec4& color );

	virtual idActorAnimationState* GetAnimationStateAdapter();
	virtual bool			UsesSkeletalAnimationChannels() const;

private:
	idSpriteVisual			spriteVisual;
	idSpriteAnimationState	spriteAnimationState;

	void					InitSpriteVisual();
	void					SyncSpriteVisual();
	void				Event_GetBillboardSprite();
	void				Event_ClearBillboardSprite();
	void				Event_SetBillboardSpriteAnimationMapping( const char* animationName, const char* spriteDeclName );
	void				Event_SetBillboardSpriteStateMapping( const char* stateName, const char* spriteDeclName );
	void				Event_ClearBillboardSpriteAnimationMappings();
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
	virtual void			Present();
	virtual void			SetModel( const char* modelname );
	idSpriteEntity*		GetBillboardSprite() const { return spriteVisual.GetEntity(); }
	void				ClearBillboardSprite();
	void				SetBillboardSpriteAnimationMapping( const char* animationName, const char* spriteDeclName );
	void				SetBillboardSpriteStateMapping( const char* stateName, const char* spriteDeclName );
	void				ClearBillboardSpriteAnimationMappings();
	virtual void			SetSkin( const idDeclSkin* skin );
	virtual void			SetShaderParm( int parmnum, float value );
	virtual void			SetColor( float red, float green, float blue );
	virtual void			SetColor( const idVec3& color );
	virtual void			SetColor( const idVec4& color );

	virtual idActorAnimationState* GetAnimationStateAdapter();
	virtual bool			UsesSkeletalAnimationChannels() const;

private:
	idSpriteVisual			spriteVisual;
	idSpriteAnimationState	spriteAnimationState;

	void					InitSpriteVisual();
	void					SyncSpriteVisual();
	void				Event_GetBillboardSprite();
	void				Event_ClearBillboardSprite();
	void				Event_SetBillboardSpriteAnimationMapping( const char* animationName, const char* spriteDeclName );
	void				Event_SetBillboardSpriteStateMapping( const char* stateName, const char* spriteDeclName );
	void				Event_ClearBillboardSpriteAnimationMappings();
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
	virtual void			SetState( const char* stateName, int blendFrames ) override;
	virtual bool			RequiresWorldModelAnchor() const override;
	virtual jointHandle_t	GetWeaponJointHandle( bool viewModel, const char* jointName ) override;
	virtual bool			GetGlobalJointTransform( bool viewModel, const jointHandle_t jointHandle, idVec3& offset, idMat3& axis ) override;
	virtual void			SetModel( const char* modelname );
	idSpriteEntity*		GetViewSpriteEntity() const { return viewSpriteVisual.GetEntity(); }
	idSpriteEntity*		GetWorldSpriteEntity() const { return worldSpriteVisual.GetEntity(); }
	void				ClearViewSprite();
	void				ClearWorldSprite();
	virtual void			SetSkin( const idDeclSkin* skin );
	virtual void			SetShaderParm( int parmnum, float value );
	virtual void			SetColor( float red, float green, float blue );
	virtual void			SetColor( const idVec3& color );
	virtual void			SetColor( const idVec4& color );
	virtual void			HideWeapon();
	virtual void			ShowWeapon();
	virtual void			HideWorldModel();
	virtual void			ShowWorldModel();
	virtual void			PresentWeapon( bool showViewModel );

private:
	idSpriteVisual			viewSpriteVisual;
	idSpriteVisual			worldSpriteVisual;
	idList<idStr>			viewAnchorNames;
	idList<idStr>			worldAnchorNames;

	void					ConfigureSpriteVisuals();
	void					RegisterSpriteWeaponAnchors();
	jointHandle_t			RegisterSpriteWeaponAnchor( idList<idStr>& names, const char* name );
	const char*				FindSpriteWeaponAnchor( const idList<idStr>& names, jointHandle_t handle ) const;
	bool					GetSpriteWeaponAnchorTransform( bool viewModel, jointHandle_t handle, idVec3& origin, idMat3& axis ) const;
	void					ApplySpriteState( const char* stateName );
	void					SyncSpriteVisuals();
	void					Event_GetViewSpriteEntity();
	void					Event_GetWorldSpriteEntity();
	void					Event_ClearViewSprite();
	void					Event_ClearWorldSprite();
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
	virtual void			Present();
	virtual void			SetModel( const char* modelname );
	idSpriteEntity*		GetBillboardSprite() const { return spriteVisual.GetEntity(); }
	void				ClearBillboardSprite();
	virtual void			SetSkin( const idDeclSkin* skin );
	virtual void			SetShaderParm( int parmnum, float value );
	virtual void			SetColor( float red, float green, float blue );
	virtual void			SetColor( const idVec3& color );
	virtual void			SetColor( const idVec4& color );

private:
	idSpriteVisual			spriteVisual;

	void					InitSpriteVisual();
	void					SyncSpriteVisual();
	void				Event_GetBillboardSprite();
	void				Event_ClearBillboardSprite();
};

#endif /* !__SPRITEGAMEPLAY_H__ */
