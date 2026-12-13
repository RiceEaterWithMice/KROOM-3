/*
===========================================================================

Doom 3 GPL Source Code
Copyright (C) 1999-2011 id Software LLC, a ZeniMax Media company.

This file is part of the Doom 3 GPL Source Code ("Doom 3 Source Code").

Doom 3 Source Code is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Doom 3 Source Code is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Doom 3 Source Code.  If not, see <http://www.gnu.org/licenses/>.

In addition, the Doom 3 Source Code is also subject to certain additional terms. You should have received a copy of these additional terms immediately following the terms and conditions of the GNU General Public License which accompanied the Doom 3 Source Code.  If not, please request a copy in writing from id Software at the address below.

If you have questions concerning this license or the applicable additional terms, you may contact in writing id Software LLC, c/o ZeniMax Media Inc., Suite 120, Rockville, Maryland 20850 USA.

===========================================================================
*/

#include "precompiled.h"
#pragma hdrstop

#include "Game_local.h"

/*
===============================================================================

	Client running game code:
	- entity events don't work and should not be issued
	- entities should never be spawned outside idGameLocal::ClientReadSnapshot

===============================================================================
*/

#define NET_MEMCPY memcpy	//HUMANHEAD rww - to easily test performance differences.
							/*
							leaving as memcpy for now because ingame profiler and codeanalyst show no performance difference whatsoever.
							i'm guessing it would just be slower on machines that don't support any of the higher level simd.
							note that it probably is faster to use simd in debug due to lack of intrinsic function optimizations,
							but, well, who cares?
							*/

// adds tags to the network protocol to detect when things go bad ( internal consistency )
// NOTE: this changes the network protocol
#ifndef ASYNC_WRITE_TAGS
	#define ASYNC_WRITE_TAGS 0
#endif

idCVar net_clientShowSnapshot( "net_clientShowSnapshot", "0", CVAR_GAME | CVAR_INTEGER, "", 0, 3, idCmdSystem::ArgCompletion_Integer<0,3> );
idCVar net_clientShowSnapshotRadius( "net_clientShowSnapshotRadius", "128", CVAR_GAME | CVAR_FLOAT, "" );
idCVar net_clientSmoothing( "net_clientSmoothing", "0.8", CVAR_GAME | CVAR_FLOAT, "smooth other clients angles and position.", 0.0f, 0.95f );
idCVar net_clientSelfSmoothing( "net_clientSelfSmoothing", "0.6", CVAR_GAME | CVAR_FLOAT, "smooth self position if network causes prediction error.", 0.0f, 0.95f );
idCVar net_clientMaxPrediction( "net_clientMaxPrediction", "1000", CVAR_SYSTEM | CVAR_INTEGER | CVAR_NOCHEAT, "maximum number of milliseconds a client can predict ahead of server." );
#ifdef _HH_NET_DEBUGGING //HUMANHEAD rww
idCVar net_statGathering( "net_statGathering", "0", CVAR_GAME | CVAR_BOOL, "", 0, 1 );
idCVar net_snapSuppress( "net_snapSuppress", "", CVAR_GAME, "", 0, 1 );
#endif //HUMANHEAD END

/*
================
idGameLocal::InitAsyncNetwork
================
*/
idCVar net_inviteOnly( "net_inviteOnly", "1", CVAR_BOOL | CVAR_ARCHIVE, "whether or not the private server you create allows friends to join or invite only" );

void idGameLocal::InitAsyncNetwork( void ) {
	int i, type;

	for ( i = 0; i < MAX_CLIENTS; i++ ) {
		for ( type = 0; type < declManager->GetNumDeclTypes(); type++ ) {
			clientDeclRemap[i][type].Clear();
		}
	}


	eventQueue.Init();
	savedEventQueue.Init();

	entityDefBits = -( idMath::BitsForInteger( declManager->GetNumDecls( DECL_ENTITYDEF ) ) + 1 );
	localClientNum = 0; // on a listen server SetLocalUser will set this right
	realClientTime = 0;
	isNewFrame = true;
	clientSmoothing = net_clientSmoothing.GetFloat();
}

/*
================
idGameLocal::ShutdownAsyncNetwork
================
*/
void idGameLocal::ShutdownAsyncNetwork( void ) {
	eventQueue.Shutdown();
	savedEventQueue.Shutdown();
}

/*
================
idGameLocal::EntInClientSnapshot

The BFG snapshot is the list of objects the client read, entities that went stale or were never sent
(net_pvsCull) are not in it.
================
*/
bool idGameLocal::EntInClientSnapshot( int entNum ) const {
	if ( !isClient ) {
		return true;
	}
	return entNum >= 0 && entNum < MAX_GENTITIES && entities[ entNum ] != NULL && entities[ entNum ]->snapshotNode.InList();
}

/*
================
idGameLocal::InitLocalClient
================
*/
void idGameLocal::InitLocalClient( int clientNum ) {
	isServer = false;
	isClient = true;
	localClientNum = clientNum;
	clientSmoothing = net_clientSmoothing.GetFloat();
}

/*
================
idGameLocal::InitClientDeclRemap
================
*/
void idGameLocal::InitClientDeclRemap( int clientNum ) {
	int type, i, num;

	for ( type = 0; type < declManager->GetNumDeclTypes(); type++ ) {

		// only implicit materials and sound shaders decls are used
		if ( type != DECL_MATERIAL && type != DECL_SOUND ) {
			continue;
		}

		num = declManager->GetNumDecls( (declType_t) type );
		clientDeclRemap[clientNum][type].Clear();
		clientDeclRemap[clientNum][type].AssureSize( num, -1 );

		// pre-initialize the remap with non-implicit decls, all non-implicit decls are always going
		// to be in order and in sync between server and client because of the decl manager checksum
		for ( i = 0; i < num; i++ ) {
			const idDecl *decl = declManager->DeclByIndex( (declType_t) type, i, false );
			if ( decl->IsImplicit() ) {
				// once the first implicit decl is found all remaining decls are considered implicit as well
				break;
			}
			clientDeclRemap[clientNum][type][i] = i;
		}
	}
}

/*
================
idGameLocal::ServerSendDeclRemapToClient
================
*/
void idGameLocal::ServerSendDeclRemapToClient( int clientNum, declType_t type, int index ) {
	idBitMsg	outMsg;
	byte		msgBuf[MAX_GAME_MESSAGE_SIZE];

	// if no client connected for this spot
	if ( entities[clientNum] == NULL ) {
		return;
	}
	// increase size of list if required
	if ( index >= clientDeclRemap[clientNum][type].Num() ) {
		clientDeclRemap[clientNum][(int)type].AssureSize( index + 1, -1 );
	}
	// if already remapped
	if ( clientDeclRemap[clientNum][(int)type][index] != -1 ) {
		return;
	}

	const idDecl *decl = declManager->DeclByIndex( type, index, false );
	if ( decl == NULL ) {
		gameLocal.Error( "server tried to remap bad %s decl index %d", declManager->GetDeclNameFromType( type ), index );
		return;
	}

	// set the index at the server
	clientDeclRemap[clientNum][(int)type][index] = index;

	// write update to client
	outMsg.Init( msgBuf, sizeof( msgBuf ) );
	outMsg.BeginWriting();
	outMsg.WriteByte( type );
	outMsg.WriteInt( index );
	outMsg.WriteString( decl->GetName() );
	gameLocal.ServerSendReliable( clientNum, GAME_RELIABLE_MESSAGE_REMAP_DECL, outMsg );
}

/*
================
idGameLocal::ServerRemapDecl
================
*/
int idGameLocal::ServerRemapDecl( int clientNum, declType_t type, int index ) {

	// only implicit materials and sound shaders decls are used
	if ( type != DECL_MATERIAL && type != DECL_SOUND ) {
		return index;
	}

	if ( clientNum == -1 ) {
		for ( int i = 0; i < MAX_CLIENTS; i++ ) {
			ServerSendDeclRemapToClient( i, type, index );
		}
	} else {
		ServerSendDeclRemapToClient( clientNum, type, index );
	}
	return index;
}

/*
================
idGameLocal::ClientRemapDecl
================
*/
int idGameLocal::ClientRemapDecl( declType_t type, int index ) {

	// only implicit materials and sound shaders decls are used
	if ( type != DECL_MATERIAL && type != DECL_SOUND ) {
		return index;
	}

	// negative indexes are sometimes used for NULL decls
	if ( index < 0 ) {
		return index;
	}

	// make sure the index is valid
	if ( clientDeclRemap[localClientNum][(int)type].Num() == 0 ) {
		gameLocal.Error( "client received decl index %d before %s decl remap was initialized", index, declManager->GetDeclNameFromType( type ) );
		return -1;
	}
	if ( index >= clientDeclRemap[localClientNum][(int)type].Num() ) {
		gameLocal.Error( "client received unmapped %s decl index %d from server", declManager->GetDeclNameFromType( type ), index );
		return -1;
	}
	if ( clientDeclRemap[localClientNum][(int)type][index] == -1 ) {
		gameLocal.Error( "client received unmapped %s decl index %d from server", declManager->GetDeclNameFromType( type ), index );
		return -1;
	}
	return clientDeclRemap[localClientNum][type][index];
}


/*
================
idGameLocal::ServerClientConnect
================
*/
void idGameLocal::ServerClientConnect( int clientNum ) {
	// make sure no parasite entity is left
	if ( entities[ clientNum ] ) {
		common->DPrintf( "ServerClientConnect: remove old player entity\n" );
		delete entities[ clientNum ];
	}
	userInfo[ clientNum ].Clear();
	mpGame.ServerClientConnect( clientNum );
	Printf( "client %d connected.\n", clientNum );

}

/*
================
idGameLocal::SaveEntityNetworkEvent
================
*/
void idGameLocal::SaveEntityNetworkEvent( const idEntity *ent, int eventId, const idBitMsg *msg ) {
	entityNetEvent_t *event;

	event = savedEventQueue.Alloc();
	event->spawnId = GetSpawnId( ent );
	event->event = eventId;
	event->time = time;
#ifdef _HH_NET_EVENT_TYPE_VALIDATION //HUMANHEAD rww
	event->entTypeId = ent->GetType()->typeNum;
#endif //HUMANHEAD END
	if ( msg ) {
		event->paramsSize = msg->GetSize();
		NET_MEMCPY( event->paramsBuf, msg->GetData(), msg->GetSize() ); //HUMANHEAD rww - testing out performance for simd memcpy
	} else {
		event->paramsSize = 0;
	}

	savedEventQueue.Enqueue( event, idEventQueue::OUTOFORDER_IGNORE );
}

/*
================
idGameLocal::WriteGameStateToSnapshot
================
*/
void idGameLocal::WriteGameStateToSnapshot( idBitMsgDelta &msg ) const {
	int i;

	for( i = 0; i < MAX_GLOBAL_SHADER_PARMS; i++ ) {
		msg.WriteFloat( globalShaderParms[i] );
	}

	mpGame.WriteToSnapshot( msg );
}

/*
================
idGameLocal::ReadGameStateFromSnapshot
================
*/
void idGameLocal::ReadGameStateFromSnapshot( const idBitMsgDelta &msg ) {
	int i;

	for( i = 0; i < MAX_GLOBAL_SHADER_PARMS; i++ ) {
		globalShaderParms[i] = msg.ReadFloat();
	}

	mpGame.ReadFromSnapshot( msg );
}



/*
================
idGameLocal::NetworkEventWarning
================
*/
void idGameLocal::NetworkEventWarning( const entityNetEvent_t *event, const char *fmt, ... ) {
	char buf[1024];
	int length = 0;
	va_list argptr;

	//HUMANHEAD rww - take cent bits into account
	int entityNum	= event->spawnId & ( ( 1 << GENTITYNUM_BITS_PLUSCENT ) - 1 );
	int id			= event->spawnId >> GENTITYNUM_BITS_PLUSCENT;

	length += idStr::snPrintf( buf+length, sizeof(buf)-1-length, "event %d for entity %d %d: ", event->event, entityNum, id );
	va_start( argptr, fmt );
	length = idStr::vsnPrintf( buf+length, sizeof(buf)-1-length, fmt, argptr );
	va_end( argptr );
	idStr::Append( buf, sizeof(buf), "\n" );
#ifdef _HH_NET_EVENT_TYPE_VALIDATION //HUMANHEAD rww
	if (event->entTypeId) {
		idTypeInfo *ti = idClass::GetType(event->entTypeId);
		if (ti) {
			idStr::Append(buf, sizeof(buf), "event's ent is of type '");
			idStr::Append(buf, sizeof(buf), ti->classname);
			idStr::Append(buf, sizeof(buf), "'.\n");
		}
		else {
			idStr::Append(buf, sizeof(buf), "typenum on event was invalid.\n");
		}
	}
	else {
		idStr::Append(buf, sizeof(buf), "unknown type on event.\n");
	}
#endif //HUMANHEAD END

#ifdef _HH_NET_DEBUGGING //HUMANHEAD rww
	common->Warning( "%s", buf );
#else
	common->DWarning( "%s", buf );
#endif
}

/*
================
idGameLocal::ServerProcessEntityNetworkEventQueue
================
*/
void idGameLocal::ServerProcessEntityNetworkEventQueue( void ) {
	idEntity			*ent;
	entityNetEvent_t	*event;
	idBitMsg			eventMsg;

	while ( eventQueue.Start() ) {
		event = eventQueue.Start();

		if ( event->time > time ) {
			break;
		}

		idEntityPtr< idEntity > entPtr;

		if( !entPtr.SetSpawnId( event->spawnId ) ) {
			NetworkEventWarning( event, "Entity does not exist any longer, or has not been spawned yet." );
		} else {
			ent = entPtr.GetEntity();
			assert( ent );

			eventMsg.Init( event->paramsBuf, sizeof( event->paramsBuf ) );
			eventMsg.SetSize( event->paramsSize );
			eventMsg.BeginReading();
			if ( !ent->ServerReceiveEvent( event->event, event->time, eventMsg ) ) {
				NetworkEventWarning( event, "unknown event" );
			}
		}

		entityNetEvent_t* freedEvent = eventQueue.Dequeue();
		assert( freedEvent == event );
		eventQueue.Free( event );
	}
}

//HUMANHEAD PCF rww 05/10/06 - "fix" for server-localized join messages (this is dumb).
/*
================
idGameLocal::ServerSendSpecialMessage
================
*/
void idGameLocal::ServerSendSpecialMessage( serverSpecialMsg_e msgType, int to, const char *fromNonLoc, int numTextPtrs, const char **text ) {
	idBitMsg outMsg;
	byte msgBuf[ MAX_GAME_MESSAGE_SIZE ];

	assert(SPECIALMSG_NUM < (1<<4));
	outMsg.Init( msgBuf, sizeof( msgBuf ) );
	outMsg.BeginWriting();
	outMsg.WriteString( fromNonLoc );
	outMsg.WriteBits(msgType, 4);
	outMsg.WriteBits(numTextPtrs, 8);
	for (int i = 0; i < numTextPtrs; i++) {
		outMsg.WriteString( text[i], -1, false );
	}
	gameLocal.ServerSendReliable( to, GAME_RELIABLE_MESSAGE_SPECIAL, outMsg );

	if ( to == -1 || to == localClientNum ) {
		switch (msgType) {
			//HUMANHEAD PCF rww 05/17/06
			case SPECIALMSG_ALREADYRUNNINGMAP:
			//HUMANHEAD END
			case SPECIALMSG_JOINED:
				mpGame.AddChatLine( "%s^0: %s\n", common->GetLanguageDictionary()->GetString(fromNonLoc), va(common->GetLanguageDictionary()->GetString(text[0]), text[1]) );
				break;
			//HUMANHEAD PCF rww 05/17/06
			case SPECIALMSG_JUSTONE:
				mpGame.AddChatLine( "%s^0: %s\n", common->GetLanguageDictionary()->GetString(fromNonLoc), common->GetLanguageDictionary()->GetString(text[0]) );
				break;
			//HUMANHEAD END
			default:
				break;
		}
	}
}
//HUMANHEAD END

/*
================
idGameLocal::ServerSendChatMessage
================
*/
void idGameLocal::ServerSendChatMessage( int to, const char *name, const char *text ) {
	idBitMsg outMsg;
	byte msgBuf[ MAX_GAME_MESSAGE_SIZE ];

	outMsg.Init( msgBuf, sizeof( msgBuf ) );
	outMsg.BeginWriting();
	outMsg.WriteString( name );
	outMsg.WriteString( text, -1, false );
	gameLocal.ServerSendReliable( to, GAME_RELIABLE_MESSAGE_CHAT, outMsg );

	if ( to == -1 || to == localClientNum ) {
		mpGame.AddChatLine( "%s^0: %s\n", name, text );
	}
}

/*
================
idGameLocal::ServerProcessReliableMessage
================
*/
void idGameLocal::ServerProcessReliableMessage( int clientNum, int id, const idBitMsg &msg ) {
	switch( id ) {
		//HUMANHEAD PCF rww 05/10/06 - "fix" for server-localized join messages (this is dumb).
		case GAME_RELIABLE_MESSAGE_SPECIAL: {
			Error("ServerProcessReliableMessage got GAME_RELIABLE_MESSAGE_SPECIAL.");
			break;
		}
		//HUMANHEAD END

		case GAME_RELIABLE_MESSAGE_CHAT:
		case GAME_RELIABLE_MESSAGE_TCHAT: {
			char name[128];
			char text[128];

			msg.ReadString( name, sizeof( name ) );
			msg.ReadString( text, sizeof( text ) );

			mpGame.ProcessChatMessage( clientNum, id == GAME_RELIABLE_MESSAGE_TCHAT, name, text, NULL );

			break;
		}
		case GAME_RELIABLE_MESSAGE_VCHAT: {
			int index = msg.ReadInt();
			bool team = msg.ReadBits( 1 ) != 0;
			mpGame.ProcessVoiceChat( clientNum, team, index );
			break;
		}
		case GAME_RELIABLE_MESSAGE_KILL: {
			mpGame.WantKilled( clientNum );
			break;
		}
		case GAME_RELIABLE_MESSAGE_CLIENT_USERINFO: {
			idDict info;
			msg.ReadDeltaDict( info, NULL );
			ApplyUserInfo( clientNum, info, true );
			ServerSendUserInfo( clientNum, -1 );
			break;
		}
		case GAME_RELIABLE_MESSAGE_DROPWEAPON: {
			mpGame.DropWeapon( clientNum );
			break;
		}
		case GAME_RELIABLE_MESSAGE_CALLVOTE: {
			mpGame.ServerCallVote( clientNum, msg );
			break;
		}
		case GAME_RELIABLE_MESSAGE_CASTVOTE: {
			bool vote = ( msg.ReadByte() != 0 );
			mpGame.CastVote( clientNum, vote );
			break;
		}
#if 0
		// uncomment this if you want to track when players are in a menu
		case GAME_RELIABLE_MESSAGE_MENU: {
			bool menuUp = ( msg.ReadBits( 1 ) != 0 );
			break;
		}
#endif
		case GAME_RELIABLE_MESSAGE_EVENT: {
			entityNetEvent_t *event;

			// allocate new event
			event = eventQueue.Alloc();
			eventQueue.Enqueue( event, idEventQueue::OUTOFORDER_DROP );

			event->spawnId = msg.ReadBits( 32 );
			event->event = msg.ReadByte();
			event->time = msg.ReadInt();
#ifdef _HH_NET_EVENT_TYPE_VALIDATION //HUMANHEAD rww
			event->entTypeId = msg.ReadBits(idClass::GetTypeNumBits());
#endif //HUMANHEAD END

			event->paramsSize = msg.ReadBits( idMath::BitsForInteger( MAX_EVENT_PARAM_SIZE ) );
			if ( event->paramsSize ) {
				if ( event->paramsSize > MAX_EVENT_PARAM_SIZE ) {
					NetworkEventWarning( event, "invalid param size" );
					return;
				}
				msg.ReadByteAlign();
				msg.ReadData( event->paramsBuf, event->paramsSize );
			}
			break;
		}
		default: {
			Warning( "Unknown client->server reliable message: %d", id );
			break;
		}
	}
}

/*
================
idGameLocal::ClientProcessEntityNetworkEventQueue
================
*/
void idGameLocal::ClientProcessEntityNetworkEventQueue( void ) {
	idEntity			*ent;
	entityNetEvent_t	*event;
	idBitMsg			eventMsg;

	while( eventQueue.Start() ) {
		event = eventQueue.Start();

		// only process forward, in order
		if ( event->time > time ) {
			break;
		}

		idEntityPtr< idEntity > entPtr;

		if( !entPtr.SetSpawnId( event->spawnId ) ) {
			//HUMANHEAD rww - take cent bits into account
			if( !gameLocal.entities[ event->spawnId & ( ( 1 << GENTITYNUM_BITS_PLUSCENT ) - 1 ) ] ) {
				// if new entity exists in this position, silently ignore
				NetworkEventWarning( event, "Entity does not exist any longer, or has not been spawned yet." );
			}
		} else {
			ent = entPtr.GetEntity();
			assert( ent );

			eventMsg.Init( event->paramsBuf, sizeof( event->paramsBuf ) );
			eventMsg.SetSize( event->paramsSize );
			eventMsg.BeginReading();
			if ( !ent->ClientReceiveEvent( event->event, event->time, eventMsg ) ) {
				NetworkEventWarning( event, "unknown event" );
			}
		}

		entityNetEvent_t* freedEvent = eventQueue.Dequeue();
		assert( freedEvent == event );
		eventQueue.Free( event );
	}
}

/*
================
idGameLocal::ClientProcessReliableMessage
================
*/
void idGameLocal::ClientProcessReliableMessage( int clientNum, int id, const idBitMsg &msg ) {
	int			line;
	idPlayer	*p;
	idDict		backupSI;

	InitLocalClient( clientNum );

	switch( id ) {
		case GAME_RELIABLE_MESSAGE_INIT_DECL_REMAP: {
			InitClientDeclRemap( clientNum );
			break;
		}
		case GAME_RELIABLE_MESSAGE_REMAP_DECL: {
			int type, index;
			char name[MAX_STRING_CHARS];

			type = msg.ReadByte();
			index = msg.ReadInt();
			msg.ReadString( name, sizeof( name ) );

			const idDecl *decl = declManager->FindType( (declType_t)type, name, false );
			if ( decl != NULL ) {
				if ( index >= clientDeclRemap[clientNum][type].Num() ) {
					clientDeclRemap[clientNum][type].AssureSize( index + 1, -1 );
				}
				clientDeclRemap[clientNum][type][index] = decl->Index();
			}
			break;
		}
		case GAME_RELIABLE_MESSAGE_SPAWN_PLAYER: {
			int client = msg.ReadByte();
			int spawnId = msg.ReadInt();
			if ( !entities[ client ] ) {
				SpawnPlayer( client );
				entities[ client ]->FreeModelDef();
			}
			// fix up the spawnId to match what the server says
			// otherwise there is going to be a bogus delete/new of the client entity in the first ClientReadFromSnapshot
			spawnIds[ client ] = spawnId;
			break;
		}
		case GAME_RELIABLE_MESSAGE_DELETE_ENT: {
			int spawnId = msg.ReadBits( 32 );
			idEntityPtr< idEntity > entPtr;
			if( !entPtr.SetSpawnId( spawnId ) ) {
				break;
			}
			delete entPtr.GetEntity();
			break;
		}
		//HUMANHEAD PCF rww 05/10/06 - "fix" for server-localized join messages (this is dumb).
		case GAME_RELIABLE_MESSAGE_SPECIAL: {
			char name[128];
			char text[8][128];
			msg.ReadString( name, sizeof( name ) );
			serverSpecialMsg_e msgType = (serverSpecialMsg_e)msg.ReadBits(4);
			int numTextPtrs = msg.ReadBits(8);
			for (int i = 0; i < numTextPtrs; i++) {
				msg.ReadString( text[i], sizeof(text[i]) );
			}
			switch (msgType) {
				//HUMANHEAD PCF rww 05/17/06
				case SPECIALMSG_ALREADYRUNNINGMAP:
				//HUMANHEAD END
				case SPECIALMSG_JOINED:
					mpGame.AddChatLine( "%s^0: %s\n", common->GetLanguageDictionary()->GetString(name), va(common->GetLanguageDictionary()->GetString(text[0]), text[1]) );
					break;
				//HUMANHEAD PCF rww 05/17/06
				case SPECIALMSG_JUSTONE:
					mpGame.AddChatLine( "%s^0: %s\n", common->GetLanguageDictionary()->GetString(name), common->GetLanguageDictionary()->GetString(text[0]) );
					break;
				//HUMANHEAD END
				default:
					break;
			}
			break;
		}
		//HUMANHEAD END
		case GAME_RELIABLE_MESSAGE_CHAT:
		case GAME_RELIABLE_MESSAGE_TCHAT: { // (client should never get a TCHAT though)
			char name[128];
			char text[128];
			msg.ReadString( name, sizeof( name ) );
			msg.ReadString( text, sizeof( text ) );
			mpGame.AddChatLine( "%s^0: %s\n", name, text );
			break;
		}
		case GAME_RELIABLE_MESSAGE_SOUND_EVENT: {
			snd_evt_t snd_evt = (snd_evt_t)msg.ReadByte();
			mpGame.PlayGlobalSound( -1, snd_evt );
			break;
		}
		case GAME_RELIABLE_MESSAGE_SOUND_INDEX: {
			int index = gameLocal.ClientRemapDecl( DECL_SOUND, msg.ReadInt() );
			if ( index >= 0 && index < declManager->GetNumDecls( DECL_SOUND ) ) {
				const idSoundShader *shader = declManager->SoundByIndex( index );
				mpGame.PlayGlobalSound( -1, SND_COUNT, shader->GetName() );
			}
			break;
		}
		case GAME_RELIABLE_MESSAGE_DB: {
			idMultiplayerGame::msg_evt_t msg_evt = (idMultiplayerGame::msg_evt_t)msg.ReadByte();
			int parm1, parm2;
			parm1 = msg.ReadByte( );
			parm2 = msg.ReadByte( );
			mpGame.PrintMessageEvent( -1, msg_evt, parm1, parm2 );
			break;
		}
		//HUMANHEAD rww
		case GAME_RELIABLE_MESSAGE_DB_DEATH: {
			idMultiplayerGame::msg_evt_t msg_evt = (idMultiplayerGame::msg_evt_t)msg.ReadByte();
			int parm1, parm2;
			parm1 = msg.ReadByte( );
			parm2 = msg.ReadByte( );
			int inflictorDef = gameLocal.ClientRemapDecl(DECL_ENTITYDEF, msg.ReadBits(gameLocal.entityDefBits));
			mpGame.PrintDeathMessageEvent( -1, msg_evt, parm1, parm2, inflictorDef );
			break;
		}
		//HUMANHEAD END
		case GAME_RELIABLE_MESSAGE_EVENT: {
			entityNetEvent_t *event;

			// allocate new event
			event = eventQueue.Alloc();
			eventQueue.Enqueue( event, idEventQueue::OUTOFORDER_IGNORE );

			event->spawnId = msg.ReadBits( 32 );
			event->event = msg.ReadByte();
			event->time = msg.ReadInt();
#ifdef _HH_NET_EVENT_TYPE_VALIDATION //HUMANHEAD rww
			event->entTypeId = msg.ReadBits(idClass::GetTypeNumBits());
#endif //HUMANHEAD END

			event->paramsSize = msg.ReadBits( idMath::BitsForInteger( MAX_EVENT_PARAM_SIZE ) );
			if ( event->paramsSize ) {
				if ( event->paramsSize > MAX_EVENT_PARAM_SIZE ) {
					NetworkEventWarning( event, "invalid param size" );
					return;
				}
				msg.ReadByteAlign();
				msg.ReadData( event->paramsBuf, event->paramsSize );
			}
			break;
		}
		case GAME_RELIABLE_MESSAGE_SERVERINFO: {
			idDict info;
			msg.ReadDeltaDict( info, NULL );
			gameLocal.SetServerInfo( info );
			break;
		}
		case GAME_RELIABLE_MESSAGE_RESTART: {
			MapRestart();
			break;
		}
		case GAME_RELIABLE_MESSAGE_TOURNEYLINE: {
			line = msg.ReadByte( );
			p = static_cast< idPlayer * >( entities[ clientNum ] );
			if ( !p ) {
				break;
			}
			p->tourneyLine = line;
			break;
		}
		case GAME_RELIABLE_MESSAGE_STARTVOTE: {
#if _HH_LOCALIZE_VOTESTRINGS
			char strings[16][MAX_STRING_CHARS]; //string # sent in 4 bits, can't be > 16
			const char *strPtr[16];
			int clientNum = msg.ReadByte( );
			int strType = msg.ReadBits(6);
			int numStrings = msg.ReadBits(4);
			for (int i = 0; i < numStrings; i++) {
				msg.ReadString( strings[i], sizeof( strings[i] ) );
				strPtr[i] = &strings[i][0];
			}
			mpGame.ClientStartVote( clientNum, (idMultiplayerGame::voteStringType_e)strType, numStrings, strPtr );
#else
			char voteString[ MAX_STRING_CHARS ];
			int clientNum = msg.ReadByte( );
			msg.ReadString( voteString, sizeof( voteString ) );
			mpGame.ClientStartVote( clientNum, voteString );
#endif
			break;
		}
		case GAME_RELIABLE_MESSAGE_UPDATEVOTE: {
			int result = msg.ReadByte( );
			int yesCount = msg.ReadByte( );
			int noCount = msg.ReadByte( );
			mpGame.ClientUpdateVote( (idMultiplayerGame::vote_result_t)result, yesCount, noCount );
			break;
		}
		case GAME_RELIABLE_MESSAGE_PORTALSTATES: {
			int numPortals = msg.ReadInt();
			assert( numPortals == gameRenderWorld->NumPortals() );
			for ( int i = 0; i < numPortals; i++ ) {
				gameRenderWorld->SetPortalState( (qhandle_t) (i+1), msg.ReadBits( NUM_RENDER_PORTAL_BITS ) );
			}
			break;
		}
		case GAME_RELIABLE_MESSAGE_PORTAL: {
			qhandle_t portal = msg.ReadInt();
			int blockingBits = msg.ReadBits( NUM_RENDER_PORTAL_BITS );
			assert( portal > 0 && portal <= gameRenderWorld->NumPortals() );
			gameRenderWorld->SetPortalState( portal, blockingBits );
			break;
		}
		case GAME_RELIABLE_MESSAGE_USERINFO: {
			const int num = msg.ReadByte();
			idDict info;
			msg.ReadDeltaDict( info, NULL );
			if ( num >= 0 && num < MAX_CLIENTS ) {
				userInfo[ num ] = info;
				if ( entities[ num ] && entities[ num ]->IsType( idPlayer::Type ) ) {
					static_cast<idPlayer *>( entities[ num ] )->UserInfoChanged( false );
				}
			}
			break;
		}
		case GAME_RELIABLE_MESSAGE_STARTSTATE: {
			mpGame.ClientReadStartState( msg );
			break;
		}
		case GAME_RELIABLE_MESSAGE_WARMUPTIME: {
			mpGame.ClientReadWarmupTime( msg );
			break;
		}
		default: {
			Error( "Unknown server->client reliable message: %d", id );
			break;
		}
	}
}

/*
================
idGameLocal::ClientPrediction
================
*/
gameReturn_t idGameLocal::ClientPrediction( int clientNum, const usercmd_t *clientCmds, bool lastPredictFrame ) {
	PROFILE_SCOPE("ClientPrediction", PROFMASK_NORMAL); //HUMANHEAD rww

	idEntity *ent;
	idPlayer *player;
	gameReturn_t ret;

	ret.sessionCommand[ 0 ] = '\0';

	player = static_cast<idPlayer *>( entities[clientNum] );
	if ( !player ) {
		return ret;
	}

	// check for local client lag
	//HUMANHEAD rww
	if (player->IsType(hhArtificialPlayer::Type)) {
		player->isLagged = false;
	}
	else {
	//HUMANHEAD END
		if ( gameLocal.ClientGetTimeSinceLastPacket() >= net_clientMaxPrediction.GetInteger() ) {
			player->isLagged = true;
		} else {
			player->isLagged = false;
		}
	}

	InitLocalClient( clientNum );

	// update the game time
	framenum++;
	previousTime = time;
	time += msec;
	timeRandom = time; //HUMANHEAD rww

	// update the real client time and the new frame flag
	if ( time > realClientTime ) {
		realClientTime = time;
		isNewFrame = true;
	} else {
		isNewFrame = false;
	}

	// set the user commands for this frame
	if ( clientCmds != usercmds ) {
		NET_MEMCPY( usercmds, clientCmds, numClients * sizeof( usercmds[ 0 ] ) ); //HUMANHEAD rww - testing out performance for simd memcpy
	}

	//HUMANHEAD rww - do this for portals
	SetupPlayerPVS();
	//HUMANHEAD END

	//HUMANHEAD rww - we have to sort the snapshot entities for their thinking order, because we do more complex
	//things than doom3 did with binding objects.
	//rwwFIXME must come up with a way of only setting this bool when we need to resort the list!
	sortSnapshotTeamMasters = true;
	SortSnapshotEntityList();

	// run prediction on all entities from the last snapshot
	for( ent = snapshotEntities.Next(); ent != NULL; ent = ent->snapshotNode.Next() ) {
		ent->thinkFlags |= TH_PHYSICS;
		ent->ClientPredictionThink();
	}

	//HUMANHEAD rww - client think entities, for local fx and other things that really don't need to get sent over the net.
	if (isNewFrame) {
		for (ent = activeEntities.Next(); ent != NULL; ent = ent->activeNode.Next()) {
			if (ent->fl.clientEntity) {
				ent->thinkFlags |= TH_PHYSICS;
				ent->ClientPredictionThink();
			}
		}
	}
	//HUMANHEAD END

	// service any pending events
	idEvent::ServiceEvents();

	//HUMANHEAD rww - do this for portals
	FreePlayerPVS();
	//HUMANHEAD END

	// show any debug info for this frame
	if ( isNewFrame ) {
		RunDebugInfo();
		D_DrawDebugLines();
	}

	if ( sessionCommand.Length() ) {
		idStr::Copynz( ret.sessionCommand, sessionCommand, sizeof( ret.sessionCommand ) );
	}

	return ret;
}

//HUMANHEAD rww
//HUMANHEAD END

/*
===============
idGameLocal::Tokenize
===============
*/
void idGameLocal::Tokenize( idStrList &out, const char *in ) {
	char buf[ MAX_STRING_CHARS ];
	char *token, *next;

	idStr::Copynz( buf, in, MAX_STRING_CHARS );
	token = buf;
	next = strchr( token, ';' );
	while ( token ) {
		if ( next ) {
			*next = '\0';
		}
		idStr::ToLower( token );
		out.Append( token );
		if ( next ) {
			token = next + 1;
			next = strchr( token, ';' );
		} else {
			token = NULL;
		}
	}
}


/*
===============
idEventQueue::Alloc
===============
*/
entityNetEvent_t* idEventQueue::Alloc() {
	entityNetEvent_t* event = eventAllocator.Alloc();
	event->prev = NULL;
	event->next = NULL;
	return event;
}

/*
===============
idEventQueue::Free
===============
*/
void idEventQueue::Free( entityNetEvent_t *event ) {
	// should only be called on an unlinked event!
	assert( !event->next && !event->prev );
	eventAllocator.Free( event );
}

/*
===============
idEventQueue::Shutdown
===============
*/
void idEventQueue::Shutdown() {
	eventAllocator.Shutdown();
	this->Init();
}

/*
===============
idEventQueue::Init
===============
*/
void idEventQueue::Init( void ) {
	start = NULL;
	end = NULL;
}

/*
===============
idEventQueue::Dequeue
===============
*/
entityNetEvent_t* idEventQueue::Dequeue( void ) {
	entityNetEvent_t* event = start;
	if ( !event ) {
		return NULL;
	}

	start = start->next;

	if ( !start ) {
		end = NULL;
	} else {
		start->prev = NULL;
	}

	event->next = NULL;
	event->prev = NULL;

	return event;
}

/*
===============
idEventQueue::RemoveLast
===============
*/
entityNetEvent_t* idEventQueue::RemoveLast( void ) {
	entityNetEvent_t *event = end;
	if ( !event ) {
		return NULL;
	}

	end = event->prev;

	if ( !end ) {
		start = NULL;
	} else {
		end->next = NULL;
	}

	event->next = NULL;
	event->prev = NULL;

	return event;
}

/*
===============
idEventQueue::Enqueue
===============
*/
void idEventQueue::Enqueue( entityNetEvent_t *event, outOfOrderBehaviour_t behaviour ) {
	if ( behaviour == OUTOFORDER_DROP ) {
		// go backwards through the queue and determine if there are
		// any out-of-order events
		while ( end && end->time > event->time ) {
			entityNetEvent_t *outOfOrder = RemoveLast();
			common->DWarning( "new event with id %d ( time %d ) caused removal of event with id %d ( time %d ), game time = %d.\n", event->event, event->time, outOfOrder->event, outOfOrder->time, gameLocal.time );
			Free( outOfOrder );
		}
	} else if ( behaviour == OUTOFORDER_SORT && end ) {
		// NOT TESTED -- sorting out of order packets hasn't been
		//				 tested yet... wasn't strictly necessary for
		//				 the patch fix.
		entityNetEvent_t *cur = end;
		// iterate until we find a time < the new event's
		while ( cur && cur->time > event->time ) {
			cur = cur->prev;
		}
		if ( !cur ) {
			// add to start
			event->next = start;
			event->prev = NULL;
			start = event;
		} else {
			// insert
			event->prev = cur;
			event->next = cur->next;
			cur->next = event;
		}
		return;
	}

	// add the new event
	event->next = NULL;
	event->prev = NULL;

	if ( end ) {
		end->next = event;
		event->prev = end;
	} else {
		start = event;
	}
	end = event;
}

/*
===============================================================================

	BFG idGame network entry points.

	Prey keeps its own entity serialization (WriteToSnapshot / ReadFromSnapshot on
	idBitMsgDelta) but the BFG engine owns the snapshot transport: every entity,
	the game state and every player state is one idSnapShot object and the engine
	does the per object delta compression against what each peer acknowledged.
	idBitMsgDelta is therefore used without a base (full values).

	The server is authoritative (like dhewm3 Prey). Clients run Prey's
	ClientPrediction on the snapshot entities, and the local player replays the
	usercmds the server has not acknowledged yet after every snapshot.

	Not carried over from the dhewm3 netcode: per client PVS culling and zombie
	entities (the snapshot holds every replicated entity, deleted entities arrive
	as empty objects), the decl remap (the BFG engine and game share the decl
	tables, indices are identical on both sides).

===============================================================================
*/

static const int SNAP_GAMESTATE			= 0;
static const int SNAP_PORTALS			= 1;
static const int SNAP_PLAYERSTATE		= SNAP_PORTALS + 1;
static const int SNAP_PLAYERSTATE_END	= SNAP_PLAYERSTATE + MAX_PLAYERS;
static const int SNAP_ENTITIES			= SNAP_PLAYERSTATE_END;
static const int SNAP_ENTITIES_END		= SNAP_ENTITIES + MAX_GENTITIES;
static const int SNAP_LAST_CLIENT_FRAME	= SNAP_ENTITIES_END;
static const int SNAP_LAST_CLIENT_FRAME_END = SNAP_LAST_CLIENT_FRAME + MAX_PLAYERS;

#define SNAP_BUFFER_SIZE 4096

idCVar net_pvsCull( "net_pvsCull", "0", CVAR_GAME | CVAR_BOOL, "only send entities that are in the PVS of a peer (uses the engine snapshot visMask, experimental)" );
idCVar net_clientInterpolate( "net_clientInterpolate", "1", CVAR_GAME | CVAR_BOOL, "interpolate movers and rigid bodies between snapshots (renders one snapshot interval in the past)" );
idCVar net_clientReplay( "net_clientReplay", "1", CVAR_GAME | CVAR_BOOL, "replay unacknowledged usercmds of the local player after each snapshot" );

/*
================
idGameLocal::ServerWriteSnapshot

Write the current game state to the snapshot, one object per entity.
================
*/
void idGameLocal::ServerWriteSnapshot( idSnapShot &ss ) {
	byte			buffer[ SNAP_BUFFER_SIZE ];
	idBitMsg		msg;
	idBitMsgDelta	delta;

	ss.SetTime( time );

	// game state, the lobby ids go first: the clients need them to find out who they are
	msg.InitWrite( buffer, sizeof( buffer ) );
	for ( int i = 0; i < lobbyUserIDs.Num(); i++ ) {
		lobbyUserIDs[ i ].WriteToMsg( msg );
	}
	delta.Init( NULL, NULL, &msg );
	WriteGameStateToSnapshot( delta );
	ss.S_AddObject( SNAP_GAMESTATE, ~0U, msg, "Game State" );

	// portal states (opened doors)
	msg.InitWrite( buffer, sizeof( buffer ) );
	const int numPortals = gameRenderWorld->NumPortals();
	msg.WriteLong( numPortals );
	for ( int i = 0; i < numPortals; i++ ) {
		msg.WriteBits( gameRenderWorld->GetPortalState( (qhandle_t)( i + 1 ) ), NUM_RENDER_PORTAL_BITS );
	}
	ss.S_AddObject( SNAP_PORTALS, ~0U, msg, "Portal State" );

	// player states and the last usercmd the server ran for each player
	for ( int i = 0; i < MAX_PLAYERS; i++ ) {
		if ( entities[ i ] == NULL || !entities[ i ]->IsType( idPlayer::Type ) ) {
			continue;
		}
		idPlayer *player = static_cast<idPlayer *>( entities[ i ] );
		idPlayer *spectated = player;
		if ( player->spectating && player->spectator != i && entities[ player->spectator ] && entities[ player->spectator ]->IsType( idPlayer::Type ) ) {
			spectated = static_cast<idPlayer *>( entities[ player->spectator ] );
		}

		msg.InitWrite( buffer, sizeof( buffer ) );
		delta.Init( NULL, NULL, &msg );
		spectated->WritePlayerStateToSnapshot( delta );
		ss.S_AddObject( SNAP_PLAYERSTATE + i, ~0U, msg, "Player State" );

		msg.InitWrite( buffer, sizeof( buffer ) );
		msg.WriteLong( usercmdLastClientMilliseconds[ i ] );
		ss.S_AddObject( SNAP_LAST_CLIENT_FRAME + i, ~0U, msg, "Last client frame" );
	}

	// per peer visibility. The engine sends an object to a peer only while its bit (peer + 1) is set
	// in the object's visMask; objects that are not visible go stale on that peer (BFG snapshot
	// feature, d3xp never used it). Off by default: net_pvsCull 1
	static uint32 entVisMask[ MAX_GENTITIES ];
	const bool pvsCull = net_pvsCull.GetBool() && isMultiplayer;
	if ( pvsCull ) {
		for ( int i = 0; i < MAX_GENTITIES; i++ ) {
			entVisMask[ i ] = 1;	// bit 0 is the receiving side's own index
		}
		idLobbyBase &lobby = session->GetActingGameStateLobbyBase();
		for ( int i = 0; i < MAX_CLIENTS && i < lobbyUserIDs.Num(); i++ ) {
			idPlayer *viewer = static_cast<idPlayer *>( entities[ i ] );
			if ( viewer == NULL || !viewer->IsType( idPlayer::Type ) ) {
				continue;
			}
			const int peer = lobby.PeerIndexFromLobbyUser( lobbyUserIDs[ i ] );
			if ( peer < 0 || peer + 1 >= 32 ) {
				continue;
			}
			const uint32 bit = 1U << ( peer + 1 );
			// the player we spectate decides what is relevant
			idPlayer *spectated = viewer->spectating && viewer->spectator != viewer->entityNumber && entities[ viewer->spectator ] ?
				static_cast<idPlayer *>( entities[ viewer->spectator ] ) : viewer;
			int sourceAreas[ idEntity::MAX_PVS_AREAS ];
			// don't use the PVS areas of the entity for this, they depend on animations
			const int numSourceAreas = gameRenderWorld->BoundsInAreas( spectated->GetPlayerPhysics()->GetAbsBounds(), sourceAreas, idEntity::MAX_PVS_AREAS );
			pvsHandle_t handle = pvs.SetupCurrentPVS( sourceAreas, numSourceAreas, PVS_NORMAL );
			for ( idEntity *ent = spawnedEntities.Next(); ent != NULL; ent = ent->spawnNode.Next() ) {
				if ( ent->entityNumber >= MAX_GENTITIES ) {
					continue;
				}
				// players, entities that have no area (so no way to tell) and everything in view
				if ( ent->entityNumber < MAX_CLIENTS || ent->GetNumPVSAreas() <= 0 || ent->PhysicsTeamInPVS( handle ) ) {
					entVisMask[ ent->entityNumber ] |= bit;
				}
			}
			pvs.FreeCurrentPVS( handle );
		}
	}

	// entities
	for ( idEntity *ent = spawnedEntities.Next(); ent != NULL; ent = ent->spawnNode.Next() ) {
		if ( !ent->fl.networkSync || ent->fl.clientEntity || ent->entityNumber >= MAX_GENTITIES ) {
			continue;
		}

		msg.InitWrite( buffer, sizeof( buffer ) );
		delta.Init( NULL, NULL, &msg );
		delta.WriteBits( spawnIds[ ent->entityNumber ], 32 - GENTITYNUM_BITS_PLUSCENT );
		delta.WriteBits( ent->GetType()->typeNum, idClass::GetTypeNumBits() );
		delta.WriteBits( ServerRemapDecl( -1, DECL_ENTITYDEF, ent->entityDefNumber ), entityDefBits );
		ent->WriteToSnapshot( delta );
		ss.S_AddObject( SNAP_ENTITIES + ent->entityNumber, pvsCull ? entVisMask[ ent->entityNumber ] : ~0U, msg, ent->GetName() );
	}
}

/*
================
idGameLocal::ClientReadSnapshot
================
*/
void idGameLocal::ClientReadSnapshot( const idSnapShot &ss ) {
	idBitMsg		msg;
	idBitMsgDelta	delta;
	int				playerStateObj[ MAX_PLAYERS ];
	int				ackMs = -1;
	bool			haveAck = false;

	for ( int i = 0; i < MAX_PLAYERS; i++ ) {
		playerStateObj[ i ] = -1;
	}

	if ( gameRenderWorld == NULL ) {
		return;
	}

	isServer = false;
	isClient = true;

	gameRenderWorld->DebugClearLines( time );
	gameRenderWorld->DebugClearPolygons( time );

	// the client time follows the server time, absolute times in the entity states depend on it
	if ( ss.GetTime() > time ) {
		previousTime = time;
		time = ss.GetTime();
		timeRandom = time;
		if ( msec > 0 ) {
			framenum = time / msec;
		}
	}

	// so that StartSound/StopSound doesn't risk skipping
	isNewFrame = true;

	snapshotEntities.Clear();

	for ( int o = 0; o < ss.NumObjects(); o++ ) {
		const int snapObjectNum = ss.GetObjectMsgByIndex( o, msg );
		if ( snapObjectNum < 0 ) {
			continue;
		}

		if ( snapObjectNum == SNAP_GAMESTATE ) {
			for ( int i = 0; i < lobbyUserIDs.Num(); i++ ) {
				lobbyUserIDs[ i ].ReadFromMsg( msg );
			}
			// from here on GetLocalClientNum() is meaningful
			InitLocalClient( GetLocalClientNum() );
			delta.Init( NULL, NULL, (const idBitMsg *)&msg );
			ReadGameStateFromSnapshot( delta );
			continue;
		}
		if ( snapObjectNum == SNAP_PORTALS ) {
			const int numPortals = msg.ReadLong();
			if ( numPortals == gameRenderWorld->NumPortals() ) {
				for ( int i = 0; i < numPortals; i++ ) {
					gameRenderWorld->SetPortalState( (qhandle_t)( i + 1 ), msg.ReadBits( NUM_RENDER_PORTAL_BITS ) );
				}
			}
			continue;
		}
		if ( snapObjectNum >= SNAP_PLAYERSTATE && snapObjectNum < SNAP_PLAYERSTATE_END ) {
			// applied after the entities, the player entity may not exist yet
			playerStateObj[ snapObjectNum - SNAP_PLAYERSTATE ] = o;
			continue;
		}
		if ( snapObjectNum >= SNAP_LAST_CLIENT_FRAME && snapObjectNum < SNAP_LAST_CLIENT_FRAME_END ) {
			const int playerNumber = snapObjectNum - SNAP_LAST_CLIENT_FRAME;
			usercmdLastClientMilliseconds[ playerNumber ] = msg.ReadLong();
			if ( playerNumber == localClientNum ) {
				ackMs = usercmdLastClientMilliseconds[ playerNumber ];
				haveAck = true;
			}
			continue;
		}
		if ( snapObjectNum < SNAP_ENTITIES || snapObjectNum >= SNAP_ENTITIES_END ) {
			continue;
		}

		const int entityNumber = snapObjectNum - SNAP_ENTITIES;

		if ( msg.GetSize() == 0 ) {
			// the server removed this entity
			if ( entities[ entityNumber ] && !entities[ entityNumber ]->fl.clientEntity ) {
				delete entities[ entityNumber ];
			}
			continue;
		}

		delta.Init( NULL, NULL, (const idBitMsg *)&msg );

		const int spawnId = delta.ReadBits( 32 - GENTITYNUM_BITS_PLUSCENT );
		const int typeNum = delta.ReadBits( idClass::GetTypeNumBits() );
		const int entityDefNumber = ClientRemapDecl( DECL_ENTITYDEF, delta.ReadBits( entityDefBits ) );

		idTypeInfo *typeInfo = idClass::GetType( typeNum );
		if ( !typeInfo ) {
			Error( "Unknown type number %d for entity %d with class number %d", typeNum, entityNumber, entityDefNumber );
		}

		idEntity *ent = entities[ entityNumber ];

		// if there is no entity or an entity of the wrong type
		if ( !ent || ent->GetType()->typeNum != typeNum || ent->entityDefNumber != entityDefNumber || spawnId != spawnIds[ entityNumber ] ) {
			delete ent;
			ent = NULL;

			spawnCount = spawnId;

			if ( entityNumber < MAX_CLIENTS ) {
				common->ResetPlayerInput( entityNumber );
				SpawnPlayer( entityNumber );
				ent = entities[ entityNumber ];
				if ( ent ) {
					ent->FreeModelDef();
				}
			} else {
				idDict args;
				args.SetInt( "spawn_entnum", entityNumber );
				args.Set( "name", va( "entity%d", entityNumber ) );

				if ( entityDefNumber >= 0 ) {
					if ( entityDefNumber >= declManager->GetNumDecls( DECL_ENTITYDEF ) ) {
						Error( "server has %d entityDefs instead of %d", entityDefNumber, declManager->GetNumDecls( DECL_ENTITYDEF ) );
					}
					const char *classname = declManager->DeclByIndex( DECL_ENTITYDEF, entityDefNumber, false )->GetName();
					args.Set( "classname", classname );
					if ( !SpawnEntityDef( args, &ent, true, false, true ) || !entities[ entityNumber ] || entities[ entityNumber ]->GetType()->typeNum != typeNum ) {
						Error( "Failed to spawn entity with classname '%s' of type '%s'", classname, typeInfo->classname );
					}
				} else {
					ent = SpawnEntityType( *typeInfo, &args, true );
					if ( !entities[ entityNumber ] || entities[ entityNumber ]->GetType()->typeNum != typeNum ) {
						Error( "Failed to spawn entity of type '%s'", typeInfo->classname );
					}
				}
			}
			if ( entityNumber < MAX_CLIENTS && entityNumber >= numClients ) {
				numClients = entityNumber + 1;
			}
			if ( ent == NULL ) {
				continue;
			}
		}

		ent->snapshotNode.AddToEnd( snapshotEntities );
		ent->snapshotSequence = ss.GetTime();

		if ( ent->fl.clientZombie ) {
			ent->NetResurrect();
		}

		// where the entity is shown right now, for render interpolation
		const idVec3 shownOrigin = ent->GetRenderEntity()->origin;
		const idMat3 shownAxis = ent->GetRenderEntity()->axis;
		const bool wasKnown = ent->netInterp.lastSnapWall != 0;
		ent->ReadFromSnapshot( delta );
		ent->snapshotBits = msg.GetSize() * 8;
		if ( net_clientInterpolate.GetBool() ) {
			if ( wasKnown ) {
				ent->NetInterpBegin( shownOrigin, shownAxis );
			} else {
				ent->netInterp.lastSnapWall = Sys_Milliseconds();
			}
		}
	}

	// player state of the local player (or of the player it spectates)
	const int localNum = localClientNum;
	if ( localNum >= 0 && localNum < MAX_PLAYERS && playerStateObj[ localNum ] >= 0 && entities[ localNum ] && entities[ localNum ]->IsType( idPlayer::Type ) ) {
		idPlayer *player = static_cast<idPlayer *>( entities[ localNum ] );
		idPlayer *target = player;
		if ( player->spectating && player->spectator != localNum && entities[ player->spectator ] && entities[ player->spectator ]->IsType( idPlayer::Type ) ) {
			target = static_cast<idPlayer *>( entities[ player->spectator ] );
		}

		ss.GetObjectMsgByIndex( playerStateObj[ localNum ], msg );
		delta.Init( NULL, NULL, (const idBitMsg *)&msg );
		target->ReadPlayerStateFromSnapshot( delta );

		if ( target != player ) {
			hhWeapon *weap = target->weapon.GetEntity();
			if ( weap && ( weap->GetRenderEntity()->bounds[0] == weap->GetRenderEntity()->bounds[1] ) ) {
				// update the weapon's viewmodel bounds so that the model doesn't flicker in the spectator's view
				weap->GetAnimator()->GetBounds( gameLocal.time, weap->GetRenderEntity()->bounds );
				weap->UpdateVisuals();
			}
		}

		// first time we know who we are: tell the server about our ui_* settings
		ClientSendUserInfo( false );

		// re-run the commands the server has not seen yet on top of the server state
		// (client authoritative movement: only when the server overrode our state, otherwise we kept our own)
		if ( haveAck && !player->spectating ) {
			const bool useServerState = player->IsNetOverrideActive() || !net_clientAuth.GetBool();
			ClientReplayPrediction( ackMs, ss.GetTime(), useServerState && net_clientReplay.GetBool() );
		}
	}

	// process entity events
	ClientProcessEntityNetworkEventQueue();
}

/*
================
idGameLocal::ClientReplayPrediction

The snapshot carries the server's view of the local player, which is one round
trip old. Run the usercmds the server has not acknowledged on top of it so the
local player does not jump back on every snapshot. Only the local player is
re-predicted, the rest of the world stays at the snapshot state.
================
*/
void idGameLocal::ClientReplayPrediction( int ackMs, int snapshotTime, bool apply ) {
	idPlayer *player = static_cast<idPlayer *>( entities[ localClientNum ] );
	if ( !player ) {
		return;
	}

	// drop everything the server already ran
	int first = ( predictCmdHead - numPredictCmds + MAX_PREDICT_CMDS * 2 ) % MAX_PREDICT_CMDS;
	while ( numPredictCmds > 0 && predictCmds[ first ].clientGameMilliseconds <= ackMs ) {
		first = ( first + 1 ) % MAX_PREDICT_CMDS;
		numPredictCmds--;
	}
	if ( numPredictCmds <= 0 || !apply ) {
		return;
	}

	const usercmd_t	savedCmd = usercmds[ localClientNum ];
	const int		savedRealClientTime = realClientTime;

	// the player state is the server state of the snapshot time, play the open commands on top of it
	isNewFrame = false;
	time = snapshotTime;
	for ( int i = 0; i < numPredictCmds; i++ ) {
		usercmds[ localClientNum ] = predictCmds[ ( first + i ) % MAX_PREDICT_CMDS ];
		previousTime = time;
		time += msec;
		timeRandom = time;
		player->thinkFlags |= TH_PHYSICS;
		player->ClientPredictionThink();
	}

	usercmds[ localClientNum ] = savedCmd;
	realClientTime = savedRealClientTime;
}

/*
================
idGameLocal::ClientRunFrame
================
*/
void idGameLocal::ClientRunFrame( idUserCmdMgr &cmdMgr, int activeEditors, bool lastPredictFrame, gameReturn_t &ret ) {
	ret = gameReturn_t();

	if ( gameRenderWorld == NULL ) {
		return;
	}

	editors = activeEditors;

	const int localNum = GetLocalClientNum();
	if ( localNum < 0 || localNum >= MAX_PLAYERS ) {
		return;
	}
	InitLocalClient( localNum );

	if ( entities[ localNum ] == NULL || !entities[ localNum ]->IsType( idPlayer::Type ) ) {
		// no player yet, just keep the events going
		idEvent::ServiceEvents();
		return;
	}

	hhCollisionQueryFrameScope collisionQueryFrame( collisionModelManager );

	if ( PrepareUserCmd( cmdMgr, localNum ) ) {
		// remember it for the replay after the next snapshot
		predictCmds[ predictCmdHead ] = usercmds[ localNum ];
		predictCmdHead = ( predictCmdHead + 1 ) % MAX_PREDICT_CMDS;
		if ( numPredictCmds < MAX_PREDICT_CMDS ) {
			numPredictCmds++;
		}
	}

	ret = ClientPrediction( localNum, usercmds, lastPredictFrame );

	DemoWriteGameInfo();

	// render interpolation of snapshot driven entities
	if ( net_clientInterpolate.GetBool() ) {
		for ( idEntity *ent = snapshotEntities.Next(); ent != NULL; ent = ent->snapshotNode.Next() ) {
			if ( ent->netInterp.active ) {
				ent->NetInterpApply();
			}
		}
	}

	// BFG client authoritative movement: report where we ended up, the server takes it if plausible
	if ( fetchedCmd[ localNum ] != NULL ) {
		idPlayer *localPlayer = static_cast<idPlayer *>( entities[ localNum ] );
		fetchedCmd[ localNum ]->pos = localPlayer->GetPhysics()->GetOrigin();
		fetchedCmd[ localNum ]->speedSquared = localPlayer->GetPhysics()->GetLinearVelocity().LengthSqr();
		fetchedCmd[ localNum ] = NULL;
	}

	// events whose time has come
	ClientProcessEntityNetworkEventQueue();

	ClientSendUserInfo( false );
}

/*
================
idGameLocal::ProcessReliableMessage

type is the message type the lobby delivered, msg holds only the payload.
================
*/
void idGameLocal::ProcessReliableMessage( int clientNum, int type, const idBitMsg &msg ) {
	if ( common->IsClient() ) {
		ClientProcessReliableMessage( GetLocalClientNum(), type, msg );
	} else {
		if ( clientNum < 0 ) {
			return;
		}
		ServerProcessReliableMessage( clientNum, type, msg );
	}
}

/*
================
idGameLocal::FillLocalUserInfo

The ui_* cvars of this machine, the name comes from the lobby user.
================
*/
void idGameLocal::FillLocalUserInfo( idDict &info ) const {
	info.Clear();
	cvarSystem->MoveCVarsToDict( CVAR_USERINFO, info );
	const int localNum = const_cast<idGameLocal *>( this )->GetLocalClientNum();
	if ( localNum >= 0 && localNum < MAX_CLIENTS && lobbyUserIDs[ localNum ].IsValid() ) {
		const char *name = session->GetActingGameStateLobbyBase().GetLobbyUserName( lobbyUserIDs[ localNum ] );
		if ( name && name[ 0 ] ) {
			info.Set( "ui_name", name );
		}
	}
}

/*
================
idGameLocal::ApplyUserInfo

Server side: store the user info of a player. SetUserInfo() also flips isClient
for the dhewm3 netcode, keep the BFG state intact.
================
*/
void idGameLocal::ApplyUserInfo( int clientNum, const idDict &info, bool canModify ) {
	if ( clientNum < 0 || clientNum >= MAX_CLIENTS ) {
		return;
	}
	idDict d = info;
	if ( lobbyUserIDs[ clientNum ].IsValid() ) {
		const char *name = session->GetActingGameStateLobbyBase().GetLobbyUserName( lobbyUserIDs[ clientNum ] );
		if ( name && name[ 0 ] ) {
			d.Set( "ui_name", name );
		}
	}
	const bool savedIsClient = isClient;
	SetUserInfo( clientNum, d, false, canModify );
	isClient = savedIsClient;
}

/*
================
idGameLocal::ServerSendUserInfo

Send the user info of one player to a client (toClient >= 0) or to all clients.
================
*/
void idGameLocal::ServerSendUserInfo( int clientNum, int toClient ) {
	idBitMsg	outMsg;
	byte		msgBuf[ MAX_GAME_MESSAGE_SIZE ];

	if ( clientNum < 0 || clientNum >= MAX_CLIENTS ) {
		return;
	}
	outMsg.InitWrite( msgBuf, sizeof( msgBuf ) );
	outMsg.BeginWriting();
	outMsg.WriteByte( clientNum );
	outMsg.WriteDeltaDict( userInfo[ clientNum ], NULL );
	if ( toClient >= 0 ) {
		gameLocal.ServerSendReliable( toClient, GAME_RELIABLE_MESSAGE_USERINFO, outMsg );
	} else {
		gameLocal.ServerSendReliable( -1, GAME_RELIABLE_MESSAGE_USERINFO, outMsg );
	}
}

/*
================
idGameLocal::ClientSendUserInfo

Send the ui_* cvars to the server once the player exists and again whenever they change.
================
*/
void idGameLocal::ClientSendUserInfo( bool force ) {
	if ( !common->IsClient() || localClientNum < 0 || entities[ localClientNum ] == NULL ) {
		return;
	}
	if ( !force && clientUserInfoSent && ( cvarSystem->GetModifiedFlags() & CVAR_USERINFO ) == 0 ) {
		return;
	}
	cvarSystem->ClearModifiedFlags( CVAR_USERINFO );

	idDict info;
	FillLocalUserInfo( info );
	clientUserInfoSent = true;
	lastSentUserInfo = info;

	idBitMsg	outMsg;
	byte		msgBuf[ MAX_GAME_MESSAGE_SIZE ];
	outMsg.InitWrite( msgBuf, sizeof( msgBuf ) );
	outMsg.BeginWriting();
	outMsg.WriteDeltaDict( info, NULL );
	gameLocal.ClientSendReliable( GAME_RELIABLE_MESSAGE_CLIENT_USERINFO, outMsg );
}

/*
================
idGameLocal::ServerWriteInitialMessages

Everything a client that joins needs besides the snapshot: the user info of all
players and the events that were saved for late joiners.
================
*/
void idGameLocal::ServerWriteInitialMessages( int clientNum ) {
	if ( clientNum == GetLocalClientNum() ) {
		return;
	}

	idBitMsg	outMsg;
	byte		msgBuf[ MAX_GAME_MESSAGE_SIZE ];

	// the decl remap has to be up before anything references a remapped decl (always the first reliable message)
	InitClientDeclRemap( clientNum );
	outMsg.InitWrite( msgBuf, sizeof( msgBuf ) );
	outMsg.BeginWriting();
	ServerSendReliable( clientNum, GAME_RELIABLE_MESSAGE_INIT_DECL_REMAP, outMsg );

	for ( int i = 0; i < MAX_CLIENTS; i++ ) {
		if ( entities[ i ] != NULL && i != clientNum ) {
			ServerSendUserInfo( i, clientNum );
		}
	}

	// all saved events
	for ( entityNetEvent_t *event = savedEventQueue.Start(); event; event = event->next ) {
		outMsg.InitWrite( msgBuf, sizeof( msgBuf ) );
		outMsg.BeginWriting();
		outMsg.WriteBits( event->spawnId, 32 );
		outMsg.WriteByte( event->event );
		outMsg.WriteInt( event->time );
#ifdef _HH_NET_EVENT_TYPE_VALIDATION //HUMANHEAD rww
		outMsg.WriteBits( event->entTypeId, idClass::GetTypeNumBits() );
#endif //HUMANHEAD END
		outMsg.WriteBits( event->paramsSize, idMath::BitsForInteger( MAX_EVENT_PARAM_SIZE ) );
		if ( event->paramsSize ) {
			outMsg.WriteData( event->paramsBuf, event->paramsSize );
		}
		gameLocal.ServerSendReliable( clientNum, GAME_RELIABLE_MESSAGE_EVENT, outMsg );
	}

	mpGame.ServerWriteInitialReliableMessages( clientNum );
}
