/*
===========================================================================

Prey for the BFG engine: lobby users, player sync and the reliable game message API.

The Prey game code (HUMANHEAD) is distributed under the Prey SDK EULA,
see the repository README for licensing notes.

===========================================================================
*/

#include "precompiled.h"
#pragma hdrstop

#include "Game_local.h"
#include "../Prey/prey_local.h"

/*
========================
Player/lobby mapping
========================
*/
int idGameLocal::MapPeerToClient( int peer ) const {
	idLobbyBase &lobby = session->GetActingGameStateLobbyBase();
	for ( int userNum = 0; userNum < lobbyUserIDs.Num(); ++userNum ) {
		const int peerForUser = lobby.PeerIndexFromLobbyUser( lobbyUserIDs[ userNum ] );
		if ( peerForUser == peer ) {
			return userNum;
		}
	}
	return -1;
}

int idGameLocal::GetLocalClientNum() const {
	if ( common->IsServer() && common->GetServerDedicated() ) {
		return -1;
	}

	localUserHandle_t localUserHandle = session->GetSignInManager().GetMasterLocalUserHandle();
	if ( !localUserHandle.IsValid() ) {
		return 0;
	}

	for ( int i = 0; i < lobbyUserIDs.Num(); i++ ) {
		if ( localUserHandle == lobbyUserIDs[ i ].GetLocalUserHandle() ) {
			return i;
		}
	}
	return 0;
}

/*
========================
idGameLocal::SyncPlayersWithLobbyUsers

Creates a player for each lobby user that has none yet and removes players whose
lobby user is gone. Single player: one lobby user, one player.
========================
*/
void idGameLocal::SyncPlayersWithLobbyUsers( bool initial ) {
	idLobbyBase &lobby = session->GetActingGameStateLobbyBase();
	if ( !lobby.IsHost() ) {
		return;
	}

	idStaticList< lobbyUserID_t, MAX_CLIENTS > newLobbyUsers;

	for ( int i = 0; i < lobby.GetNumLobbyUsers(); i++ ) {
		lobbyUserID_t lobbyUserID1 = lobby.GetLobbyUserIdByOrdinal( i );
		if ( !lobbyUserID1.IsValid() ) {
			continue;
		}
		if ( !initial && !lobby.IsLobbyUserLoaded( lobbyUserID1 ) ) {
			continue;
		}

		bool found = false;
		for ( int j = 0; j < MAX_PLAYERS; j++ ) {
			if ( entities[ j ] == NULL ) {
				continue;
			}
			if ( lobbyUserID1 == lobbyUserIDs[ j ] ) {
				found = true;
				break;
			}
		}
		if ( !found ) {
			newLobbyUsers.Append( lobbyUserID1 );
		}
	}

	// validate connected players
	for ( int i = 0; i < MAX_PLAYERS; i++ ) {
		if ( entities[ i ] == NULL ) {
			continue;
		}
		if ( !lobby.IsLobbyUserValid( lobbyUserIDs[ i ] ) ) {
			delete entities[ i ];
			mpGame.DisconnectClient( i );
			lobbyUserIDs[ i ] = lobbyUserID_t();
			continue;
		}
		lobby.EnableSnapshotsForLobbyUser( lobbyUserIDs[ i ] );
	}

	while ( newLobbyUsers.Num() > 0 ) {
		int freePlayerDataIndex = -1;
		for ( int i = 0; i < MAX_PLAYERS; ++i ) {
			if ( entities[ i ] == NULL ) {
				freePlayerDataIndex = i;
				break;
			}
		}
		if ( freePlayerDataIndex == -1 ) {
			break;
		}
		lobbyUserID_t lobbyUserID = newLobbyUsers[ 0 ];
		newLobbyUsers.RemoveIndex( 0 );

		ServerClientConnect( freePlayerDataIndex );
		lobbyUserIDs[ freePlayerDataIndex ] = lobbyUserID;

		// clear this player's old usercmds
		common->ResetPlayerInput( freePlayerDataIndex );
		common->UpdateLevelLoadPacifier();

		SpawnPlayer( freePlayerDataIndex );
		common->UpdateLevelLoadPacifier();

		// user info: the host knows its own cvars, remote players send theirs once their
		// player entity exists on their machine, until then they only have a name
		if ( isMultiplayer ) {
			idDict info;
			if ( freePlayerDataIndex == GetLocalClientNum() ) {
				FillLocalUserInfo( info );
			}
			ApplyUserInfo( freePlayerDataIndex, info, true );
		}

		if ( freePlayerDataIndex == GetLocalClientNum() ) {
			mpGame.EnterGame( freePlayerDataIndex );
		} else if ( isMultiplayer ) {
			// bring the new client up to date, then tell everybody about the new player
			ServerWriteInitialMessages( freePlayerDataIndex );
		}
		if ( isMultiplayer ) {
			ServerSendUserInfo( freePlayerDataIndex, -1 );
		}
	}
}

/*
===============
Reliable game messages

Same path d3xp uses: the lobby carries the game message type, the idBitMsg holds the payload.
The host never sends to itself.
===============
*/
void idGameLocal::ServerSendReliable( int clientNum, int type, idBitMsg &payload ) {
	idLobbyBase &lobby = session->GetActingGameStateLobbyBase();
	if ( clientNum < 0 ) {
		lobby.SendReliable( type, payload, false );
	} else if ( clientNum < MAX_CLIENTS && lobbyUserIDs[ clientNum ].IsValid() ) {
		if ( clientNum == GetLocalClientNum() ) {
			return;
		}
		lobby.SendReliableToLobbyUser( lobbyUserIDs[ clientNum ], type, payload );
	}
}

void idGameLocal::ServerSendReliableExcluding( int excludeClient, int type, idBitMsg &payload ) {
	for ( int i = 0; i < numClients; i++ ) {
		if ( i != excludeClient && entities[ i ] ) {
			ServerSendReliable( i, type, payload );
		}
	}
}

void idGameLocal::ClientSendReliable( int type, idBitMsg &payload ) {
	session->GetActingGameStateLobbyBase().SendReliableToHost( type, payload );
}

int idGameLocal::ServerGetClientPing( int clientNum ) {
	if ( clientNum < 0 || clientNum >= MAX_CLIENTS || !lobbyUserIDs[ clientNum ].IsValid() ) {
		return 0;
	}
	return session->GetActingGameStateLobbyBase().GetLobbyUserQoS( lobbyUserIDs[ clientNum ] );
}

int idGameLocal::ServerGetClientTimeSinceLastPacket( int clientNum ) {
	if ( clientNum < 0 || clientNum >= MAX_CLIENTS || !lobbyUserIDs[ clientNum ].IsValid() ) {
		return 0;
	}
	idLobbyBase &lobby = session->GetActingGameStateLobbyBase();
	const int peer = lobby.PeerIndexFromLobbyUser( lobbyUserIDs[ clientNum ] );
	return ( peer >= 0 ) ? lobby.GetPeerTimeSinceLastPacket( peer ) : 0;
}

int idGameLocal::ClientGetTimeSinceLastPacket() {
	idLobbyBase &lobby = session->GetActingGameStateLobbyBase();
	const int host = lobby.PeerIndexForHost();
	return ( host >= 0 ) ? lobby.GetPeerTimeSinceLastPacket( host ) : 0;
}
