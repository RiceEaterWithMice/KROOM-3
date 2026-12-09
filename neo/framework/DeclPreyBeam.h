/*
===========================================================================

KROOM-3 GPL Source Code
Copyright (C) 1993-2012 id Software LLC, a ZeniMax Media company.

This file is part of the KROOM-3 GPL Source Code, distributed under the terms of the
GNU General Public License version 3 (or later) plus the Doom 3 BFG Edition additional terms.

Prey (2006) "beam" decl. The decl grammar follows the Prey2006 reconstruction
(RiceEaterWithMice/Prey2006, framework/DeclPreyBeam.cpp, itself derived from Karin's
idTech4A++ / Harmattan port, GPLv3). Reimplemented here against the BFG decl manager.

===========================================================================
*/

#ifndef __DECLPREYBEAM_H__
#define __DECLPREYBEAM_H__

/*
===============================================================================

	hhDeclBeam

	beam <name> {
		numNodes <int>					// clamped to MAX_BEAM_NODES
		numBeams <int>
		<material> {					// one block per sub beam, up to MAX_BEAMS
			thickness <float>
			taperEnds <bool>
			flat <bool>
			quadOriginShader <material>	quadOriginSize <float>
			quadEndShader <material>	quadEndSize <float>
			SplineLinearToTarget | SplineArcToTarget | ConvertSplineToNodes | NodeLinearToTarget
			SplineAdd <index> ( x, y, z )
			SplineAddSin | SplineAddSinTime | SplineAddSinTimeScaled <index> ( x, y, z ) ( px, py, pz )
			NodeElectric ( x, y, z )
		}
	}

===============================================================================
*/

const int MAX_BEAMS			= 8;
const int MAX_BEAM_NODES	= 32;		// HUMANHEAD: max nodes per beam, shared with the beam render model

typedef enum
{
	BEAMCMD_SplineLinearToTarget,
	BEAMCMD_SplineArcToTarget,
	BEAMCMD_SplineAdd,
	BEAMCMD_SplineAddSin,
	BEAMCMD_SplineAddSinTim,
	BEAMCMD_SplineAddSinTimeScaled,
	BEAMCMD_ConvertSplineToNodes,
	BEAMCMD_NodeLinearToTarget,
	BEAMCMD_NodeElectric,
	BEAMCMD_NUM
} beamCmdTypes_t;

typedef struct
{
	beamCmdTypes_t		type;
	int					index;		// optional data
	idVec3				offset;		// optional data
	idVec3				phase;		// optional data
} beamCmd_t;

class hhDeclBeam : public idDecl
{
public:
	hhDeclBeam();

	virtual size_t			Size() const;
	virtual const char* 	DefaultDefinition() const;
	virtual bool			Parse( const char* text, const int textLength, bool allowBinaryVersion );
	virtual void			FreeData();
	virtual void			Print() const;

public:
	int						numNodes;
	int						numBeams;

	float					thickness[MAX_BEAMS];
	bool					bFlat[MAX_BEAMS];
	bool					bTaperEndPoints[MAX_BEAMS];
	const idMaterial* 		shader[MAX_BEAMS];
	const idMaterial* 		quadShader[MAX_BEAMS][2];
	float					quadSize[MAX_BEAMS][2];
	idList<beamCmd_t>		cmds[MAX_BEAMS];

private:
	bool					ParseBeam( idLexer& src, int beamNum );
};

#endif /* !__DECLPREYBEAM_H__ */
