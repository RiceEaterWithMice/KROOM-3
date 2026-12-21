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

#ifndef __SPRITEVISUAL_H__
#define __SPRITEVISUAL_H__

class idEntity;
class idSpriteEntity;
class idRenderModel;

/*
===============================================================================

	idSpriteVisual

	A composition layer which hosts an idSpriteEntity on another gameplay
	entity. The host keeps its original physics, animation, AI, prediction,
	scripting, and networking responsibilities.

===============================================================================
*/
class idSpriteVisual
{
public:
	explicit				idSpriteVisual( idEntity* owner = NULL );
	~idSpriteVisual();

	bool					Init( idEntity* parent, const idDict& sourceArgs, const char* declKey,
								const char* prefix, bool networkSync );
	void					Clear();

	void					SetOwner( idEntity* parent );
	idSpriteEntity*			GetEntity() const;
	bool					IsConfigured() const
	{
		return configured;
	}

	void					SetHidden( bool hidden );
	void					SyncRenderFlags();
	void					CaptureOwnerModel();
	void					SuppressOwnerModel();
	void					RestoreOwnerModel();
	static void				SuppressEntityModel( idEntity* entity );

	void					Save( idSaveGame* savefile ) const;
	void					Restore( idRestoreGame* savefile );

private:
	idEntity*				owner;
	int						spriteSpawnId;
	bool					configured;
	bool					ownsEntity;
	const idRenderModel*	baseModel;
	idStr					spriteDeclName;
	idStr					spriteEntityName;
};

#endif /* !__SPRITEVISUAL_H__ */
