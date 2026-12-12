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

#ifndef __PREY_DEFINES_H__
#define __PREY_DEFINES_H__

/*
===============================================================================

	Build switches the Prey game code expects. In Prey 2006 these lived in
	framework/Licensee.h, framework/BuildDefines.h and preyengine/profiler.h
	of the engine; the BFG engine does not carry them, so the game module
	defines the subset it uses here. Values follow the release (GOLD) build.

===============================================================================
*/

#define GAME_PLAYERDEFNAME				"player_tommy"
#define GAME_PLAYERDEFNAME_MP			"player_tommy_mp"

#define SINGLE_MAP_BUILD				1
#define PARTICLE_BOUNDS					1
#define GAMEPORTAL_PVS					1		// PVS flows through game portals
#define GAMEPORTAL_SOUND				1		// sound flows through game portals
#define _HH_CLIP_FASTSECTORS			1
#define _HH_INLINED_PROC_CLIPMODELS		0
#define _HH_RENDERDEMO_HACKS			0
#define _HH_MYGAMES_SAVES				0
#define _HH_LOCALIZE_VOTESTRINGS		1

// The deathwalk level is appended to the world by the engine (render world area +
// collision models via idCollisionModelManager::AppendMap), the deathwalk map name
// comes from idCommon::GetDeathwalkMapName / ShouldAppendLevel.
#define DEATHWALK_AUTOLOAD				1

#define GOLD							1
#define CONSOLE_IDENTITY				0
#define REMOTE_DMAP						0
#define INGAME_DEBUGGER_ENABLED			0
#define INGAME_PROFILER_ENABLED			0
#define GAMEPAD_SUPPORT					0
#define GERMAN_VERSION					0
#define NEW_MESH_TRANSFORM				0
#define SIMD_SHADOW						0
#define MULTICORE						0
#define DEBUG_SOUND_LOG					0
#define AUTOMAP							0
#define XENON							0
#define VENOM							0
#define __HH_DONGLE__					0

#define PROFILE_DEBUG					0

// profiling is compiled out
#define PROFMASK_NORMAL					0x0001
#define PROFMASK_RENDERING				0x0002
#define PROFMASK_AI						0x0004
#define PROFMASK_PHYSICS				0x0008
#define PROFMASK_COMBAT					0x0010
#define PROFMASK_ALL					0xffff

#define PROFILE_START(n, m)
#define PROFILE_STOP(n, m)
#define PROFILE_SCOPE(n, m)
#define PROFILE_START_EXPENSIVE(n, m)
#define PROFILE_STOP_EXPENSIVE(n, m)
#define PROFILE_SCOPE_EXPENSIVE(n, m)


// ---- dhewm3-era names the Prey game code still uses ----------------------

#ifndef TRUE
#define TRUE							1
#endif
#ifndef FALSE
#define FALSE							0
#endif
#define BOOL							int
#define DWORD							unsigned int

// The BFG engine runs the game at a fixed 60Hz usercmd rate (16/17 msec frames),
// the Prey code was written against exactly 60Hz.
#define USERCMD_HZ						60
#define USERCMD_MSEC					( 1000 / USERCMD_HZ )
#define USERCMD_ONE_OVER_HZ				( 1.0f / USERCMD_HZ )

#define INTSIGNBITSET( i )				INT32_SIGNBITSET( i )
#define INTSIGNBITNOTSET( i )			INT32_SIGNBITNOTSET( i )
#define FLOATSIGNBITSET( f )			IEEE_FLT_SIGNBITSET( f )
#define FLOATSIGNBITNOTSET( f )			IEEE_FLT_SIGNBITNOTSET( f )

#ifndef DotProduct
#define DotProduct( a, b )				( ( a )[0] * ( b )[0] + ( a )[1] * ( b )[1] + ( a )[2] * ( b )[2] )
#endif

// BFG has no userinfo cvar flag, player settings travel as persistent player info
#define CVAR_USERINFO					0

#define BUILD_OS						OSTYPESTRING
#define D3_ARCH							CPUSTRING
#define BUILD_DEBUG						""

// usercmd bits and impulses that Prey adds (see framework/UsercmdGen.h)
const int BUTTON_MLOOK				= BIT( 9 );
const int IMPULSE_17				= 17;
const int IMPULSE_20				= 20;
const int IMPULSE_40				= 40;


#ifndef MIN_FOV
#define MIN_FOV					50.0f
#define MAX_FOV					120.0f
#endif

#define PREY_LEGACY_NETCODE		0	// dhewm3 style snapshot/reliable netcode kept for reference while MP is ported to idSnapShot

#endif /* !__PREY_DEFINES_H__ */
