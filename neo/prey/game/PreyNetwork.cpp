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

static idPreyNetworkShim	preyNetworkShim;
idPreyNetworkShim *			networkSystem = &preyNetworkShim;

/*
================
SplitMessage

Splits a Prey style reliable message (type byte first) into the type and a message
holding the remaining payload.
================
*/
static bool SplitMessage( const idBitMsg &msg, int &type, idBitMsg &payload, byte *buf, int bufSize ) {
	const int size = msg.GetSize();
	if ( size < 1 || size - 1 > bufSize ) {
		return false;
	}
	type = msg.GetReadData()[0];
	payload.InitWrite( buf, bufSize );
	payload.WriteData( msg.GetReadData() + 1, size - 1 );
	return true;
}

/*
================
idPreyNetworkShim::ServerSendReliableMessage
================
*/
void idPreyNetworkShim::ServerSendReliableMessage( int clientNum, const idBitMsg &msg ) {
	byte buf[ MAX_GAME_MESSAGE_SIZE ];
	idBitMsg payload;
	int type;
	if ( !SplitMessage( msg, type, payload, buf, sizeof( buf ) ) ) {
		return;
	}
	idLobbyBase &lobby = session->GetActingGameStateLobbyBase();
	if ( clientNum < 0 ) {
		lobby.SendReliable( type, payload, false );
	} else if ( clientNum < MAX_CLIENTS ) {
		if ( common->IsServer() && clientNum == gameLocal.localClientNum ) {
			// the host never sends messages to itself
			return;
		}
		lobby.SendReliableToLobbyUser( gameLocal.lobbyUserIDs[ clientNum ], type, payload );
	}
}

/*
================
idPreyNetworkShim::ServerSendReliableMessageExcluding
================
*/
void idPreyNetworkShim::ServerSendReliableMessageExcluding( int excludeClient, const idBitMsg &msg ) {
	for ( int i = 0; i < gameLocal.numClients; i++ ) {
		if ( i != excludeClient && gameLocal.entities[ i ] ) {
			ServerSendReliableMessage( i, msg );
		}
	}
}

/*
================
idPreyNetworkShim::ClientSendReliableMessage
================
*/
void idPreyNetworkShim::ClientSendReliableMessage( const idBitMsg &msg ) {
	byte buf[ MAX_GAME_MESSAGE_SIZE ];
	idBitMsg payload;
	int type;
	if ( !SplitMessage( msg, type, payload, buf, sizeof( buf ) ) ) {
		return;
	}
	session->GetActingGameStateLobbyBase().SendReliableToHost( type, payload );
}

int idPreyNetworkShim::ServerGetClientPing( int clientNum ) {
	if ( clientNum < 0 || clientNum >= MAX_CLIENTS || !gameLocal.lobbyUserIDs[ clientNum ].IsValid() ) {
		return 0;
	}
	return session->GetActingGameStateLobbyBase().GetLobbyUserQoS( gameLocal.lobbyUserIDs[ clientNum ] );
}

int idPreyNetworkShim::ServerGetClientTimeSinceLastPacket( int clientNum ) {
	if ( clientNum < 0 || clientNum >= MAX_CLIENTS || !gameLocal.lobbyUserIDs[ clientNum ].IsValid() ) {
		return 0;
	}
	idLobbyBase &lobby = session->GetActingGameStateLobbyBase();
	const int peer = lobby.PeerIndexFromLobbyUser( gameLocal.lobbyUserIDs[ clientNum ] );
	return ( peer >= 0 ) ? lobby.GetPeerTimeSinceLastPacket( peer ) : 0;
}

int idPreyNetworkShim::ClientGetTimeSinceLastPacket() {
	idLobbyBase &lobby = session->GetActingGameStateLobbyBase();
	const int host = lobby.PeerIndexForHost();
	return ( host >= 0 ) ? lobby.GetPeerTimeSinceLastPacket( host ) : 0;
}
