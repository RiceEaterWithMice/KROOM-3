/*
===========================================================================

Prey for the BFG engine: simple idGame queries used by the engine.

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
