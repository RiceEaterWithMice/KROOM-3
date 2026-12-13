/*
===========================================================================

Prey for the BFG engine: glue between the Prey game code (dhewm3 style
idGame usage) and the BFG idGame interface (framework/Game.h).

The Prey game code (HUMANHEAD) is distributed under the Prey SDK EULA,
see the repository README for licensing notes.

===========================================================================
*/

#include "precompiled.h"
#pragma hdrstop

#include "Game_local.h"
#include "../Prey/prey_local.h"

extern idCVar net_clientSmoothing;


/*
========================
idGameLocal::GetSSEndTime / GetSSStartTime
========================
*/
int idGameLocal::GetSSEndTime() const {
	return ssEndTime;
}

int idGameLocal::GetSSStartTime() const {
	return ssStartTime;
}

/*
========================
idGameLocal::SetInterpolation
========================
*/
void idGameLocal::SetInterpolation( const float fraction, const int serverGameMS, const int _ssStartTime, const int _ssEndTime ) {
	netInterpolationPct = fraction;
	previousServerTime = serverTime;
	serverTime = serverGameMS;
	ssStartTime = _ssStartTime;
	ssEndTime = _ssEndTime;
}

/*
========================
idGameLocal::PrepareUserCmd

Fetches the next usercmd of a player from the BFG command manager into Prey's
one-command-per-player array. Returns true when a new command was consumed.
========================
*/
bool idGameLocal::PrepareUserCmd( idUserCmdMgr &cmdMgr, int playerNum ) {
	bool consumed = false;

	fetchedCmd[ playerNum ] = NULL;

	// a remote player whose commands piled up (network burst) runs behind its own input for as long
	// as the backlog lasts: collapse the oldest ones, keeping their button presses so no jump or
	// shot is lost, and leave a small jitter buffer
	int heldButtons = 0;
	if ( playerNum != GetLocalClientNum() ) {
		static const int maxBacklog = 6;
		static const int keepBacklog = 3;
		if ( cmdMgr.GetNumUnreadFrames( playerNum ) > maxBacklog ) {
			while ( cmdMgr.GetNumUnreadFrames( playerNum ) > keepBacklog && cmdMgr.HasUserCmdForPlayer( playerNum ) ) {
				heldButtons |= cmdMgr.GetWritableUserCmdForPlayer( playerNum ).buttons;
			}
		}
	}

	if ( cmdMgr.HasUserCmdForPlayer( playerNum ) ) {
		// advances the read pointer
		usercmd_t &src = cmdMgr.GetWritableUserCmdForPlayer( playerNum );
		src.buttons |= heldButtons;
		usercmds[ playerNum ] = src;
		fetchedCmd[ playerNum ] = &src;
		consumed = true;
	} else if ( playerNum != GetLocalClientNum() ) {
		// remote player ran out of commands: stand still, keep the buttons
		usercmds[ playerNum ].forwardmove = 0;
		usercmds[ playerNum ].rightmove = 0;
	}

	// Prey reads upmove for jump/crouch; BFG derives them from the button bits
	usercmds[ playerNum ].upmove = 0;
	if ( usercmds[ playerNum ].buttons & BUTTON_JUMP ) {
		usercmds[ playerNum ].upmove = 127;
	} else if ( usercmds[ playerNum ].buttons & BUTTON_CROUCH ) {
		usercmds[ playerNum ].upmove = -127;
	}
	usercmdFresh[ playerNum ] = consumed;
	return consumed;
}

/*
========================
idGameLocal::RunFrame

BFG entry point. The engine hands us an idUserCmdMgr, Prey's frame loop works
on one usercmd per player and frame, so pull the next command for each player
here and run Prey's own frame (hhGameLocal::RunFramePrey).
========================
*/
void idGameLocal::RunFrame( idUserCmdMgr &cmdMgr, int activeEditors, gameReturn_t &ret ) {
	ret = gameReturn_t();

	if ( gameRenderWorld == NULL ) {
		return;
	}

	hhCollisionQueryFrameScope collisionQueryFrame( collisionModelManager );

	for ( int i = 0; i < MAX_PLAYERS; i++ ) {
		if ( entities[ i ] == NULL || !entities[ i ]->IsType( idPlayer::Type ) ) {
			continue;
		}
		if ( PrepareUserCmd( cmdMgr, i ) ) {
			// tell clients which of their commands have been run (prediction replay)
			usercmdLastClientMilliseconds[ i ] = usercmds[ i ].clientGameMilliseconds;
		}
	}

	// host: propagate changed ui_* cvars of the local player to everyone
	if ( isMultiplayer && common->IsServer() && ( cvarSystem->GetModifiedFlags() & CVAR_USERINFO ) ) {
		cvarSystem->ClearModifiedFlags( CVAR_USERINFO );
		const int localNum = GetLocalClientNum();
		if ( localNum >= 0 && entities[ localNum ] ) {
			idDict info;
			FillLocalUserInfo( info );
			ApplyUserInfo( localNum, info, true );
			ServerSendUserInfo( localNum, -1 );
		}
	}

	// the engine may run a frame before the lobby has been synced
	numClients = Max( numClients, 0 );

	gameReturn_t preyRet = RunFramePrey( usercmds, activeEditors );
	DemoWriteGameInfo();
	ret = preyRet;
}

/*
========================
idGameLocal::Draw
========================
*/
bool idGameLocal::Draw( int clientNum ) {
	if ( clientNum == -1 ) {
		// dedicated server: keep the sound listener alive
		if ( gameSoundWorld ) {
			gameSoundWorld->PlaceListener( vec3_origin, mat3_identity, -1, "Undefined" );
		}
		return false;
	}

	if ( common->IsMultiplayer() && session->GetState() == idSession::INGAME ) {
		return mpGame.Draw( clientNum );
	}

	// chose the optimized or legacy device context code
	uiManager->SetDrawingDC();

	hhPlayer *player = static_cast<hhPlayer *>( entities[ clientNum ] );
	if ( player == NULL || player->GetRenderView() == NULL ) {
		return false;
	}

	// render the scene
	if ( player->InVehicle() ) {
		player->playerView.RenderPlayerView( player->GetVehicleInterfaceLocal()->GetHUD() );
	} else {
		player->playerView.RenderPlayerView( player->hud );
	}

#if INGAME_DEBUGGER_ENABLED
	debugger.UpdateDebugger();
#endif

	return true;
}

/*
========================
idGameLocal::HandlePlayerGuiEvent

Prey drives its in-world guis through usercmd mouse deltas in idPlayer::UpdateFocus,
so there is nothing to consume here.
========================
*/
bool idGameLocal::HandlePlayerGuiEvent( const sysEvent_t *ev ) {
	return false;
}

/*
========================
idGameLocal::Preload
========================
*/
void idGameLocal::Preload( const idPreloadManifest &manifest ) {
	// Prey has no preload manifest for animations, cache happens on first use
}

/*
========================
idGameLocal::GetSaveGameDetails
========================
*/
void idGameLocal::GetSaveGameDetails( idSaveGameDetails &gameDetails ) {
	idPlayer *player = GetClientByNum( 0 );

	const char *locationStr = "";
	if ( player ) {
		idLocationEntity *locationEnt = LocationForPoint( player->GetEyePosition() );
		if ( locationEnt ) {
			locationStr = locationEnt->GetLocation();
		}
	}

	idStrStatic< MAX_OSPATH > shortMapName = mapFileName;
	shortMapName.StripFileExtension();
	shortMapName.StripLeading( "maps/" );

	const idDeclEntityDef *mapDef = static_cast<const idDeclEntityDef *>( declManager->FindType( DECL_MAPDEF, shortMapName, false ) );
	const char *mapPrettyName = mapDef ? idLocalization::GetString( mapDef->dict.GetString( "name", shortMapName ) ) : shortMapName.c_str();
	int playTimeMs = static_cast<int>( GetTimePlayed() );

	declManager->SetDictInt( &gameDetails.descriptors, SAVEGAME_DETAIL_FIELD_EXPANSION, 0 );
	declManager->SetDictStr( &gameDetails.descriptors, SAVEGAME_DETAIL_FIELD_MAP, mapPrettyName );
	declManager->SetDictStr( &gameDetails.descriptors, SAVEGAME_DETAIL_FIELD_MAP_LOCATE, locationStr );
	idStrStatic< MAX_OSPATH > mapFileNoExt = mapFileName;
	mapFileNoExt.StripFileExtension();
	declManager->SetDictStr( &gameDetails.descriptors, SAVEGAME_DETAIL_FIELD_MAP_FILE, mapFileNoExt.c_str() );
	declManager->SetDictInt( &gameDetails.descriptors, SAVEGAME_DETAIL_FIELD_SAVE_VERSION, SAVEGAME_VERSION );
	declManager->SetDictInt( &gameDetails.descriptors, SAVEGAME_DETAIL_FIELD_DIFFICULTY, 0 );
	declManager->SetDictInt( &gameDetails.descriptors, SAVEGAME_DETAIL_FIELD_PLAYTIME, playTimeMs );

	// the descriptors file is used later when saving, so the date has to be populated now
	gameDetails.date = ::time( NULL );
}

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

		ServerClientConnect( freePlayerDataIndex, "" );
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
			const bool savedIsClient = isClient;
			ApplyUserInfo( freePlayerDataIndex, info, true );
			isClient = savedIsClient;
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
========================
Simple queries used by the engine
========================
*/
int idGameLocal::GetTimeGroupTime( int timeGroup ) {
	return time;
}

int idGameLocal::GetMPGameModes( const char ***gameModes, const char ***gameModesDisplay ) {
	// Prey multiplayer: deathmatch and team deathmatch
	static const char *modes[] = { "Deathmatch", "Team DM", NULL };
	static const char *modesDisplay[] = { "#str_mpmode_dm", "#str_mpmode_tdm", NULL };
	*gameModes = modes;
	*gameModesDisplay = modesDisplay;
	return 2;
}

void idGameLocal::GetClientStats( int clientNum, char *data, const int len ) {
	mpGame.PlayerStats( clientNum, data, len );
}

void idGameLocal::GetAimAssistAngles( idAngles &angles ) {
	angles.Zero();
}

float idGameLocal::GetAimAssistSensitivity() {
	return 1.0f;
}

bool idGameLocal::GetActiveTonemapState( int &preset, float &exposure, float &saturation, float &contrast, float &hdrKey ) {
	return false;
}

bool idGameLocal::IsPDAOpen() const {
	// Prey's PDA is a world gui, it does not need the controls inhibited by the engine
	return false;
}

bool idGameLocal::IsPlayerChatting() const {
	idPlayer *player = GetLocalPlayer();
	return player && ( player->isChatting > 0 ) && !player->spectating;
}

bool idGameLocal::InhibitControls() {
	return ( mainMenuLocal.IsActive() || IsPlayerChatting() );
}

bool idGameLocal::SkipCinematicScene() {
	return SkipCinematic();
}

bool idGameLocal::CheckInCinematic() {
	return inCinematic;
}

void idGameLocal::StartDemoPlayback( idRenderWorld *renderworld ) {
	gameRenderWorld = renderworld;
	smokeParticles->Init();
}

/*
================
idGameLocal::DemoWriteGameInfo

BFG demos record the render world (entity defs, lights, sound world commands); the game only has to
record its time so playback runs on the recorded clock.
================
*/
void idGameLocal::DemoWriteGameInfo() {
	if ( common->WriteDemo() != NULL ) {
		common->WriteDemoInt( DS_GAME );
		common->WriteDemoInt( GCMD_GAMETIME );
		common->WriteDemoInt( previousTime );
		common->WriteDemoInt( time );
		common->WriteDemoInt( framenum );
		common->WriteDemoInt( realClientTime );
	}
}

bool idGameLocal::ProcessDemoCommand( idDemoFile *readDemo ) {
	int cmd = GCMD_UNKNOWN;

	if ( !common->ReadDemoInt( cmd ) ) {
		return false;
	}

	switch ( cmd ) {
		case GCMD_GAMETIME:
			common->ReadDemoInt( previousTime );
			common->ReadDemoInt( time );
			common->ReadDemoInt( framenum );
			common->ReadDemoInt( realClientTime );
			break;
		default:
			common->Error( "Bad demo game command '%d' in demo stream", cmd );
			break;
	}
	return true;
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

/*
===============
Captions

BFG closed captions (sound shader -> caption decl, driven by idSoundChannel::UpdateVolume) are
presented through Prey's own HUD subtitle path: the gui states and named events that hhSound,
hhMonsterAI and hhTarget_Subtitle already use ("subtitletext", "DisplaySubtitle", ...).

The sound system calls SetCaption every frame while a captioned channel is audible and
ClearCaptions every frame while it is not, so both are idempotent. Priority works as in BFG:
a lower number wins, a caption of a different shader with a higher number is ignored.
===============
*/
static idStr				preyCaptionShader;
static idStr				preyCaptionText;
static int					preyCaptionPriority = 1000;
static const idUserInterface *preyCaptionHud = NULL;			// the hud the caption was put on
static bool					preyCaptionVisible = false;

void idGameLocal::ClearCaptions( idStr shaderName ) {
	idPlayer *player = GetLocalPlayer();
	if ( !player || !player->hud ) {
		preyCaptionVisible = false;
		return;
	}
	if ( !preyCaptionVisible || preyCaptionHud != player->hud || preyCaptionShader.Icmp( shaderName ) ) {
		return;
	}

	player->hud->HandleNamedEvent( "RemoveSubtitle" );
	preyCaptionVisible = false;
	preyCaptionText.Clear();
	preyCaptionShader.Clear();
	preyCaptionPriority = 1000;
}

void idGameLocal::SetCaption( idStr caption, idVec4 color, int priority, idStr shaderName ) {
	idPlayer *player = GetLocalPlayer();
	if ( !player || !player->hud ) {
		return;
	}

	if ( preyCaptionHud != player->hud ) {
		// new hud (map change), whatever was showing is gone
		preyCaptionHud = player->hud;
		preyCaptionVisible = false;
		preyCaptionPriority = 1000;
	}

	if ( preyCaptionVisible && preyCaptionShader.Icmp( shaderName ) && priority > preyCaptionPriority ) {
		return;
	}

	// caption text is a language key (#str_...) or plain text
	const char *text = common->GetLanguageDictionary()->GetString( caption.c_str() );
	if ( preyCaptionVisible && !preyCaptionShader.Icmp( shaderName ) && preyCaptionText == text ) {
		return;
	}

	// color is not mapped, the Prey hud gui owns the subtitle look
	player->hud->SetStateInt( "subtitlefadetime", 0 );
	player->hud->SetStateInt( "subtitlex", 0 );
	player->hud->SetStateInt( "subtitley", 400 );
	player->hud->SetStateInt( "subtitlecentered", true );
	player->hud->SetStateString( "subtitletext", text );
	player->hud->StateChanged( time );
	player->hud->HandleNamedEvent( "DisplaySubtitle" );

	preyCaptionVisible = true;
	preyCaptionText = text;
	preyCaptionShader = shaderName;
	preyCaptionPriority = priority;
}
