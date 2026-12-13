/*
===========================================================================

Prey for the BFG engine: demo playback and recording.

The Prey game code (HUMANHEAD) is distributed under the Prey SDK EULA,
see the repository README for licensing notes.

===========================================================================
*/

#include "precompiled.h"
#pragma hdrstop

#include "Game_local.h"
#include "../Prey/prey_local.h"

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
