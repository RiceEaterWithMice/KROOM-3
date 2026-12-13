/*
===========================================================================

Prey for the BFG engine: closed captions through the Prey hud.

The Prey game code (HUMANHEAD) is distributed under the Prey SDK EULA,
see the repository README for licensing notes.

===========================================================================
*/

#include "precompiled.h"
#pragma hdrstop

#include "Game_local.h"
#include "../Prey/prey_local.h"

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
