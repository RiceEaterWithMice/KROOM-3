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
on one usercmd per player and frame (usercmds[]), so pull the next command for
each player first, then run the game frame.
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
			player->Think();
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
					ent->Think();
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
						ent->Think();
					}
					num++;
				}
			} else {
				num = 0;
				for( ent = activeEntities.Next(); ent != NULL; ent = ent->activeNode.Next() ) {
					// HUMANHEAD JRM
					if( !ent->CheckDormant() ) {
						ent->Think();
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

		// build the return value
		ret.sessionCommand[0] = 0;

		// see if a target_sessionCommand has forced a changelevel
		if ( sessionCommand.Length() ) {
			idStr::Copynz( ret.sessionCommand, sessionCommand, sizeof( ret.sessionCommand ) );
			sessionCommand.Clear();	// the game thread may run ahead of the session, do not hand the same command out twice
			break;
		}

		// make sure we don't loop forever when skipping a cinematic
		if ( skipCinematic && ( time > cinematicMaxSkipTime ) ) {
			Warning( "Exceeded maximum cinematic skip length.  Cinematic may be looping infinitely." );
			skipCinematic = false;
			break;
		}
	} while( ( inCinematic || ( time < cinematicStopTime ) ) && skipCinematic );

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
