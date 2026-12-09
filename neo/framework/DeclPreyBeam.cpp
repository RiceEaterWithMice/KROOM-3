/*
===========================================================================

KROOM-3 GPL Source Code
Copyright (C) 1993-2012 id Software LLC, a ZeniMax Media company.

This file is part of the KROOM-3 GPL Source Code, distributed under the terms of the
GNU General Public License version 3 (or later) plus the Doom 3 BFG Edition additional terms.

Prey (2006) "beam" decl, see DeclPreyBeam.h for the grammar and provenance.
Differences from the Prey2006 reconstruction:
- thickness is parsed as a float (was truncated by ParseInt)
- FreeData resets everything so reloadDecls does not append duplicate commands
- no memset over the non POD idList members
- a beam block overflow is a warning + MakeDefault, not a fatal common->Error

===========================================================================
*/

#include "precompiled.h"
#pragma hdrstop

static const char* beamCmdTypeNames[BEAMCMD_NUM] =
{
	"SplineLinearToTarget",
	"SplineArcToTarget",
	"SplineAdd",
	"SplineAddSin",
	"SplineAddSinTime",
	"SplineAddSinTimeScaled",
	"ConvertSplineToNodes",
	"NodeLinearToTarget",
	"NodeElectric",
};

static void Beam_ParseVec3( idLexer& src, idVec3& vec )
{
	src.ExpectTokenString( "(" );
	vec.x = src.ParseFloat();
	src.ExpectTokenString( "," );
	vec.y = src.ParseFloat();
	src.ExpectTokenString( "," );
	vec.z = src.ParseFloat();
	src.ExpectTokenString( ")" );
}

static void Beam_ParseCmd( idLexer& src, beamCmd_t& cmd )
{
	switch( cmd.type )
	{
		case BEAMCMD_SplineAdd:
			cmd.index = src.ParseInt();
			Beam_ParseVec3( src, cmd.offset );
			break;
		case BEAMCMD_SplineAddSin:
		case BEAMCMD_SplineAddSinTim:
		case BEAMCMD_SplineAddSinTimeScaled:
			cmd.index = src.ParseInt();
			Beam_ParseVec3( src, cmd.offset );
			Beam_ParseVec3( src, cmd.phase );
			break;
		case BEAMCMD_NodeElectric:
			Beam_ParseVec3( src, cmd.offset );
			break;
		default:
			break;
	}
}

/*
=================
hhDeclBeam::hhDeclBeam
=================
*/
hhDeclBeam::hhDeclBeam()
{
	FreeData();
}

/*
=================
hhDeclBeam::Size
=================
*/
size_t hhDeclBeam::Size() const
{
	return sizeof( hhDeclBeam );
}

/*
=================
hhDeclBeam::DefaultDefinition
=================
*/
const char* hhDeclBeam::DefaultDefinition() const
{
	return "{ }";
}

/*
=================
hhDeclBeam::FreeData
=================
*/
void hhDeclBeam::FreeData()
{
	numNodes = 0;
	numBeams = 0;
	for( int i = 0; i < MAX_BEAMS; i++ )
	{
		thickness[i] = 0.0f;
		bFlat[i] = false;
		bTaperEndPoints[i] = false;
		shader[i] = NULL;
		quadShader[i][0] = quadShader[i][1] = NULL;
		quadSize[i][0] = quadSize[i][1] = 0.0f;
		cmds[i].Clear();
	}
}

/*
=================
hhDeclBeam::ParseBeam
=================
*/
bool hhDeclBeam::ParseBeam( idLexer& src, int beamNum )
{
	idToken token;
	idList<beamCmd_t>& cmdList = cmds[beamNum];

	while( src.ReadToken( &token ) )
	{
		if( token == "}" )
		{
			return true;
		}

		if( !token.Icmp( "thickness" ) )
		{
			thickness[beamNum] = src.ParseFloat();
		}
		else if( !token.Icmp( "taperEnds" ) )
		{
			bTaperEndPoints[beamNum] = src.ParseBool();
		}
		else if( !token.Icmp( "flat" ) )
		{
			bFlat[beamNum] = src.ParseBool();
		}
		else if( !token.Icmp( "quadOriginSize" ) )
		{
			quadSize[beamNum][0] = src.ParseFloat();
		}
		else if( !token.Icmp( "quadEndSize" ) )
		{
			quadSize[beamNum][1] = src.ParseFloat();
		}
		else if( !token.Icmp( "quadOriginShader" ) )
		{
			src.ReadToken( &token );
			quadShader[beamNum][0] = declManager->FindMaterial( token );
		}
		else if( !token.Icmp( "quadEndShader" ) )
		{
			src.ReadToken( &token );
			quadShader[beamNum][1] = declManager->FindMaterial( token );
		}
		else
		{
			int m;
			for( m = 0; m < BEAMCMD_NUM; m++ )
			{
				if( !token.Icmp( beamCmdTypeNames[m] ) )
				{
					beamCmd_t cmd;
					cmd.type = ( beamCmdTypes_t )m;
					cmd.index = 0;
					cmd.offset.Zero();
					cmd.phase.Zero();
					Beam_ParseCmd( src, cmd );
					cmdList.Append( cmd );
					break;
				}
			}
			if( m == BEAMCMD_NUM )
			{
				src.Warning( "unknown token '%s' in beam decl '%s'", token.c_str(), GetName() );
				src.SkipRestOfLine();
			}
		}
	}

	src.Warning( "unexpected end of file in beam decl '%s'", GetName() );
	return false;
}

/*
=================
hhDeclBeam::Parse
=================
*/
bool hhDeclBeam::Parse( const char* text, const int textLength, bool allowBinaryVersion )
{
	idLexer src;
	idToken	token;

	src.LoadMemory( text, textLength, GetFileName(), GetLineNum() );
	src.SetFlags( DECL_LEXER_FLAGS );
	src.SkipUntilString( "{" );

	int beamNum = 0;
	while( src.ReadToken( &token ) )
	{
		if( token == "}" )
		{
			break;
		}

		if( !token.Icmp( "numNodes" ) )
		{
			numNodes = src.ParseInt();
		}
		else if( !token.Icmp( "numBeams" ) )
		{
			numBeams = src.ParseInt();
		}
		else
		{
			// <material> { ... }
			if( beamNum >= MAX_BEAMS )
			{
				src.Warning( "beam decl '%s' has more than %d beams", GetName(), MAX_BEAMS );
				MakeDefault();
				return false;
			}
			if( !src.ExpectTokenString( "{" ) || !ParseBeam( src, beamNum ) )
			{
				MakeDefault();
				return false;
			}
			shader[beamNum] = declManager->FindMaterial( token );
			beamNum++;
		}
	}

	numNodes = idMath::ClampInt( 0, MAX_BEAM_NODES, numNodes );
	numBeams = idMath::ClampInt( 0, beamNum, numBeams );
	return true;
}

/*
=================
hhDeclBeam::Print
=================
*/
void hhDeclBeam::Print() const
{
	common->Printf( "beam '%s': %d nodes, %d beams\n", GetName(), numNodes, numBeams );
	for( int i = 0; i < numBeams; i++ )
	{
		common->Printf( "  [%d] %s thickness %.2f%s%s, %d commands\n", i, shader[i] ? shader[i]->GetName() : "<none>",
						thickness[i], bFlat[i] ? " flat" : "", bTaperEndPoints[i] ? " taper" : "", cmds[i].Num() );
	}
}
