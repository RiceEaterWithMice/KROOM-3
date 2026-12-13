/*
===========================================================================

Prey for the BFG engine: game frame, usercmd fetch, drawing.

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

idCVar net_usercmd_timing_debug( "net_usercmd_timing_debug", "0", CVAR_GAME | CVAR_BOOL, "Print messages about usercmd timing." );

/*
========================
idGameLocal::RunSingleUserCmd

Runs one think of a player with the given command (server and single player; the client
predicts through ClientPrediction). fresh is false for commands that are repeated or
synthesized because the manager had none.
========================
*/
void idGameLocal::RunSingleUserCmd( usercmd_t &cmd, idPlayer &player, bool fresh ) {
	player.cmdFresh = fresh;
	player.HandleUserCmds( cmd );
	player.Think();

	// Keep track of the client time of the usercmd we just ran. We will send this back to clients
	// in a snapshot so they know when they can stop predicting certain things.
	usercmdLastClientMilliseconds[ player.entityNumber ] = cmd.clientGameMilliseconds;
}

/*
========================
idGameLocal::RunAllUserCmdsForPlayer

Same flow as d3xp: runs a think for each usercmd the player has queued, but leaves a few
commands in the buffer so there is something to process while we wait for more from the network.
========================
*/
void idGameLocal::RunAllUserCmdsForPlayer( idUserCmdMgr &cmdMgr, const int playerNumber ) {
	assert( playerNumber < MAX_PLAYERS );

	if ( entities[ playerNumber ] == NULL || !entities[ playerNumber ]->IsType( idPlayer::Type ) ) {
		return;
	}

	idPlayer &player = static_cast< idPlayer & >( *entities[ playerNumber ] );

	// Only run a single userCmd each game frame for local players, otherwise when
	// we are running < 60fps things like footstep sounds may get started right on top
	// of each other instead of spread out in time.
	if ( player.IsLocallyControlled() ) {
		if ( cmdMgr.HasUserCmdForPlayer( playerNumber ) ) {
			if ( net_usercmd_timing_debug.GetBool() ) {
				idLib::Printf( "[%d]Running local cmd for player %d, %d buffered.\n",
							   common->GetGameFrame(), playerNumber, cmdMgr.GetNumUnreadFrames( playerNumber ) );
			}
			RunSingleUserCmd( cmdMgr.GetWritableUserCmdForPlayer( playerNumber ), player, true );
		} else {
			usercmd_t repeated = player.usercmd;
			RunSingleUserCmd( repeated, player, false );
		}
		return;
	}

	// Only the server runs remote commands.
	if ( common->IsClient() ) {
		return;
	}

	// Make sure to run a command for remote players. May duplicate the previous command
	// if the server is running faster, or run an "empty" command if the buffer underflows.
	if ( cmdMgr.HasUserCmdForPlayer( player.entityNumber ) ) {
		const int clientTimeOfNextCommand = cmdMgr.GetNextUserCmdClientTime( playerNumber );
		const int timeDeltaBetweenClientCommands = clientTimeOfNextCommand - lastCmdRunTimeOnClient[ playerNumber ];
		const int timeSinceServerRanLastCommand = gameLocal.time - lastCmdRunTimeOnServer[ playerNumber ];
		int clientTimeRunSoFar = 0;

		// Handle clients who may be running faster than the server. Potentially runs multiple
		// usercmds so that the server can catch up.
		if ( timeDeltaBetweenClientCommands - timeSinceServerRanLastCommand <= 1 ) {
			while ( clientTimeRunSoFar < ( timeSinceServerRanLastCommand - 1 ) && cmdMgr.HasUserCmdForPlayer( player.entityNumber ) ) {
				usercmd_t &currentCommand = cmdMgr.GetWritableUserCmdForPlayer( playerNumber );
				RunSingleUserCmd( currentCommand, player, true );
				lastCmdRunTimeOnClient[ playerNumber ] = currentCommand.clientGameMilliseconds;
				lastCmdRunTimeOnServer[ playerNumber ] = gameLocal.serverTime;
				clientTimeRunSoFar += timeDeltaBetweenClientCommands;
				if ( clientTimeRunSoFar == 0 ) {
					// Hack to avoid infinite loop
					break;
				}
				if ( net_usercmd_timing_debug.GetBool() ) {
					idLib::Printf( "[%d]Running initial cmd for player %d, %d buffered, %d so far, %d serverDelta.\n",
								   common->GetGameFrame(), playerNumber, cmdMgr.GetNumUnreadFrames( playerNumber ),
								   clientTimeRunSoFar, timeSinceServerRanLastCommand );
				}
			}
		} else {
			// If we get here, it is likely that the client is running at 60Hz but the server
			// is running at 120Hz. Duplicate the previous usercmd and run it so that the server doesn't starve.
			usercmd_t lastPlayerCmd = player.usercmd;
			RunSingleUserCmd( lastPlayerCmd, player, false );
			if ( net_usercmd_timing_debug.GetBool() ) {
				idLib::Printf( "[%d]Running duplicated command for player %d to prevent server from starving. clientCmdTimeDelta = %d, runCmdTimeDeltaOnServer = %d.\n",
							   common->GetGameFrame(), playerNumber, timeDeltaBetweenClientCommands, timeSinceServerRanLastCommand );
			}
		}
	} else {
		// Run an "empty" cmd, ran out of buffer.
		usercmd_t emptyCmd = player.usercmd;
		emptyCmd.forwardmove = 0;
		emptyCmd.rightmove = 0;
		RunSingleUserCmd( emptyCmd, player, false );
		lastCmdRunTimeOnServer[ playerNumber ] = gameLocal.serverTime;
		if ( net_usercmd_timing_debug.GetBool() ) {
			idLib::Printf( "[%d]Ran out of commands for player %d.\n", common->GetGameFrame(), playerNumber );
		}
	}

	// For remote players on the server, run enough commands to leave only a buffer that will hold
	// us over for a number of milliseconds equal to the net_ucmdRate + one frame.
	const int MaxExtraCommandsPerFrame = 15;
	int numPasses = 0;

	for ( ; numPasses < MaxExtraCommandsPerFrame; numPasses++ ) {
		// Add some extra time to smooth out network inconsistencies.
		const int extraFrameMilliseconds = FRAME_TO_MSEC( common->GetGameFrame() + 2 ) - FRAME_TO_MSEC( common->GetGameFrame() );
		const int millisecondBuffer = MSEC_ALIGN_TO_FRAME( cvarSystem->GetCVarInteger( "net_ucmdRate" ) + extraFrameMilliseconds );

		if ( !cmdMgr.HasUserCmdForClientTimeBuffer( playerNumber, millisecondBuffer ) ) {
			break;
		}

		usercmd_t &currentCommand = cmdMgr.GetWritableUserCmdForPlayer( playerNumber );
		if ( net_usercmd_timing_debug.GetBool() ) {
			idLib::Printf( "[%d]Pass %d, running extra cmd for player %d, %d buffered\n", common->GetGameFrame(), numPasses, playerNumber, cmdMgr.GetNumUnreadFrames( playerNumber ) );
		}

		RunSingleUserCmd( currentCommand, player, true );
		lastCmdRunTimeOnClient[ playerNumber ] = currentCommand.clientGameMilliseconds;
		lastCmdRunTimeOnServer[ playerNumber ] = gameLocal.serverTime;
	}
}

/*
========================
idGameLocal::RunEntityThink

Players run one think per usercmd, everything else one think per frame.
========================
*/
void idGameLocal::RunEntityThink( idEntity &ent, idUserCmdMgr &cmdMgr ) {
	if ( ent.entityNumber < MAX_PLAYERS && ent.IsType( idPlayer::Type ) ) {
		RunAllUserCmdsForPlayer( cmdMgr, ent.entityNumber );
	} else {
		ent.Think();
	}
}

/*
========================
idGameLocal::BuildReturnValue

Fills out gameReturn_t, called on server and clients (as d3xp does).
========================
*/
void idGameLocal::BuildReturnValue( gameReturn_t &ret ) {
	ret.sessionCommand[ 0 ] = 0;
	ret.syncNextGameFrame = false;
	ret.vibrationLow = 0;
	ret.vibrationHigh = 0;

	// see if a target_sessionCommand has forced a changelevel
	if ( sessionCommand.Length() ) {
		idStr::Copynz( ret.sessionCommand, sessionCommand, sizeof( ret.sessionCommand ) );
		sessionCommand.Clear();	// the game thread may run ahead of the session, do not hand the same command out twice
	}
}

/*
========================
idGameLocal::RunFrame

BFG entry point. The engine hands us an idUserCmdMgr, players run one think per
usercmd (RunEntityThink), everything else one think per frame.
========================
*/
void idGameLocal::RunFrame( idUserCmdMgr &cmdMgr, int activeEditors, gameReturn_t &ret ) {
	ret = gameReturn_t();

	if ( gameRenderWorld == NULL ) {
		return;
	}

	hhCollisionQueryFrameScope collisionQueryFrame( collisionModelManager );

	// the engine may run a frame before the lobby has been synced
	numClients = Max( numClients, 0 );

	// exposing editor flag so debugger does not miss any script calls during load/startup
	editors = activeEditors;

	idEntity *	ent;
	int			num;
	float		ms;
	idTimer		timer_think, timer_events, timer_singlethink;
	idPlayer *	player;
	const renderView_t *view;
	// HUMANHEAD pdm
	idTimer		timer_singledormant;
	bool		dormant;
	const float thinkalpha = 0.98f;	// filter with historical timings
	// HUMANHEAD END

#ifdef _DEBUG
	if ( isMultiplayer ) {
		assert( !isClient );
	}
#endif

	player = GetLocalPlayer();

	if ( !isMultiplayer && g_stopTime.GetBool() ) {
		// clear any debug lines from a previous frame
		gameRenderWorld->DebugClearLines( time + 1 );

		// Fake these categories so it still displays any that are in the history when time is stopped
		{	PROFILE_SCOPE("Misc_Think", PROFMASK_NORMAL);		}
		{	PROFILE_SCOPE("Dormant Tests", PROFMASK_NORMAL);	}
		{	PROFILE_SCOPE("Sound", PROFMASK_NORMAL);			}
		{	PROFILE_SCOPE("Animation", PROFMASK_NORMAL);		}
		{	PROFILE_SCOPE("Scripting", PROFMASK_NORMAL);		}

		if ( player ) {
			RunAllUserCmdsForPlayer( cmdMgr, player->entityNumber );
			if ( player->InVehicle() && player->GetVehicleInterface() ) {
				if ( player->GetVehicleInterface()->GetVehicle() ) {
					player->GetVehicleInterface()->GetVehicle()->Think();
				}
			}
		}
	} else do {
		// update the game time
		framenum++;
		previousTime = time;
		time = FRAME_TO_MSEC( framenum );	// BFG frames are 16/17 msec at 60 Hz
		msec = time - previousTime;
		realClientTime = time;
		timeRandom = time; //HUMANHEAD rww

#ifdef GAME_DLL
		// allow changing SIMD usage on the fly
		if ( com_forceGenericSIMD.IsModified() ) {
			idSIMD::InitProcessor( "game", com_forceGenericSIMD.GetBool() );
		}
#endif

		// make sure the random number counter is used each frame so random events
		// are influenced by the player's actions
		random.RandomInt();

		if ( player ) {
			// update the renderview so that any gui videos play from the right frame
			view = player->GetRenderView();
			if ( view ) {
				gameRenderWorld->SetRenderView( view );
			}
		}

		// clear any debug lines from a previous frame
		gameRenderWorld->DebugClearLines( time );

		// clear any debug polygons from a previous frame
		gameRenderWorld->DebugClearPolygons( time );

		// free old smoke particles
		smokeParticles->FreeSmokes();

		// process events on the server
		ServerProcessEntityNetworkEventQueue();

		// update our gravity vector if needed.
		UpdateGravity();

		// create a merged pvs for all players
		SetupPlayerPVS();

		// sort the active entity list
		SortActiveEntityList();

		timer_think.Clear();
		timer_think.Start();
		PROFILE_START("Misc_Think", PROFMASK_NORMAL);	// HUMANHEAD pdm

		// HUMANHEAD pdm: This loop reworked to support debugger and dormant timings
		// let entities think
		if ( g_timeentities.GetFloat() || g_debugger.GetInteger() || g_dormanttests.GetBool()) {
			num = 0;
			for( ent = activeEntities.Next(); ent != NULL; ent = ent->activeNode.Next() ) {
				if ( g_cinematic.GetBool() && inCinematic && !ent->cinematic ) {
					ent->GetPhysics()->UpdateTime( time );
					continue;
				}
				dormant = false;
				timer_singledormant.Clear();
				if (!ent->fl.neverDormant) {
					timer_singledormant.Start();
					dormant = ent->CheckDormant();
					timer_singledormant.Stop();
				}

				timer_singlethink.Clear();
				if( !dormant ) {
					timer_singlethink.Start();
					RunEntityThink( *ent, cmdMgr );
					timer_singlethink.Stop();
				}

				ms = timer_singlethink.Milliseconds();
				if ( g_timeentities.GetFloat() && ms >= g_timeentities.GetFloat() ) {
					gameLocal.Printf( "%d: entity '%s': %.1f ms\n", time, ent->name.c_str(), ms );
				}
				if (g_debugger.GetInteger() || g_dormanttests.GetBool()) {
					ent->thinkMS = ent->thinkMS*thinkalpha + (1.0-thinkalpha)*ms;
				}
				if (g_dormanttests.GetBool() && !ent->fl.neverDormant) {
					float msDormant = timer_singledormant.Milliseconds();
					ent->dormantMS = ent->dormantMS*thinkalpha + (1.0f-thinkalpha)*msDormant;

					if (ent->dormantMS > ent->thinkMS && !dormant) {
						// If we're spending more time on dormant checks than on actually thinking,
						// turn dormant checks off on that class.
						Printf("%30s Dms=%6.4f Tms=%6.4f\n", ent->GetClassname(), ent->dormantMS, ent->thinkMS);
					}
				}
				num++;
			}
		} else {
			if ( inCinematic ) {
				num = 0;
				for( ent = activeEntities.Next(); ent != NULL; ent = ent->activeNode.Next() ) {
					if ( g_cinematic.GetBool() && !ent->cinematic ) {
						ent->GetPhysics()->UpdateTime( time );
						continue;
					}
					// HUMANHEAD JRM
					if( !ent->CheckDormant() ) {
						RunEntityThink( *ent, cmdMgr );
					}
					num++;
				}
			} else {
				num = 0;
				for( ent = activeEntities.Next(); ent != NULL; ent = ent->activeNode.Next() ) {
					// HUMANHEAD JRM
					if( !ent->CheckDormant() ) {
						RunEntityThink( *ent, cmdMgr );
					}
					num++;
				}
			}
		}

		// remove any entities that have stopped thinking
		if ( numEntitiesToDeactivate ) {
			idEntity *next_ent;
			int c = 0;
			for( ent = activeEntities.Next(); ent != NULL; ent = next_ent ) {
				next_ent = ent->activeNode.Next();
				if ( !ent->thinkFlags ) {
					ent->activeNode.Remove();
					c++;
				}
			}
			//assert( numEntitiesToDeactivate == c );
			numEntitiesToDeactivate = 0;
		}

		PROFILE_STOP("Misc_Think", PROFMASK_NORMAL);

		timer_think.Stop();
		timer_events.Clear();
		timer_events.Start();

		// service any pending events
		idEvent::ServiceEvents();

		timer_events.Stop();

		// free the player pvs
		FreePlayerPVS();

		// do multiplayer related stuff
		if ( isMultiplayer ) {
			mpGame.Run();
		}

		// display how long it took to calculate the current game frame
		if ( g_frametime.GetBool() ) {
			Printf( "game %d: all:%.1f th:%.1f ev:%.1f %d ents \n",
				time, timer_think.Milliseconds() + timer_events.Milliseconds(),
				timer_think.Milliseconds(), timer_events.Milliseconds(), num );
		}

		// see if a target_sessionCommand has forced a changelevel
		if ( sessionCommand.Length() ) {
			break;
		}

		// make sure we don't loop forever when skipping a cinematic
		if ( skipCinematic && ( time > cinematicMaxSkipTime ) ) {
			Warning( "Exceeded maximum cinematic skip length.  Cinematic may be looping infinitely." );
			skipCinematic = false;
			break;
		}
	} while( ( inCinematic || ( time < cinematicStopTime ) ) && skipCinematic );

	BuildReturnValue( ret );
	ret.syncNextGameFrame = skipCinematic;
	if ( skipCinematic ) {
		soundSystem->SetMute( false );
		skipCinematic = false;		
	}

	// show any debug info for this frame
	RunDebugInfo();
	D_DrawDebugLines();

	DemoWriteGameInfo();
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
