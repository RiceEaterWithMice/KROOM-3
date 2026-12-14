/*
===========================================================================

Prey (2006) renderprog, translated from the ARB glprog "distort.vfp"
Original program: Copyright (C) 2006 Human Head Studios, Inc. (Prey SDK EULA applies)
Translation for KROOM-3 (RBDOOM-3-BFG derived renderer, GPL v3 for the surrounding framework).

vertexParm N -> rpUser(N), fragmentParm N -> rpUser(8+N), fragmentMap N -> samp(N)

===========================================================================
*/

#include "renderprogs/global.inc.hlsl"

// texture 0 is _currentRender
// texture 1 is a normal map that deforms texture 0

// *INDENT-OFF*
uniform float4 rpUser0 : register(c128); // vertexParm 0: scroll (xy = scale, zw = offset)
uniform float4 rpUser1 : register(c129); // vertexParm 1: deform magnitude

struct VS_IN {
	float4 position : POSITION;
	float2 texcoord : TEXCOORD0;
	float4 normal : NORMAL;
	float4 tangent : TANGENT;
	float4 color : COLOR0;
	float4 color2 : COLOR1;
};

struct VS_OUT {
	float4 position		: POSITION;
	float4 texcoord0	: TEXCOORD0;
	float4 texcoord1	: TEXCOORD1;
	float4 texcoord2	: TEXCOORD2;
	float4 texcoord3	: TEXCOORD3;
	float4 texcoord4	: TEXCOORD4;
	float4 texcoord6	: TEXCOORD6;
};
// *INDENT-ON*

void main( VS_IN vertex, out VS_OUT result )
{
	float4 vNormal = vertex.normal * 2.0 - 1.0;
	float4 vTangent = vertex.tangent * 2.0 - 1.0;
	float3 vBinormal = cross( vNormal.xyz, vTangent.xyz ) * vTangent.w;

	result.position.x = dot4( vertex.position, rpMVPmatrixX );
	result.position.y = dot4( vertex.position, rpMVPmatrixY );
	result.position.z = dot4( vertex.position, rpMVPmatrixZ );
	result.position.w = dot4( vertex.position, rpMVPmatrixW );

	// texture 0 takes the texture coordinates and adds a scroll
	result.texcoord0 = float4( vertex.texcoord.xy * rpUser0.xy + rpUser0.zw, 0.0, 0.0 );

	// texture 1 takes the deform magnitude and scales it by the projection distance
	float4 R0 = float4( 1.0, 0.0, dot4( vertex.position, rpModelViewMatrixZ ), 1.0 );
	float projX = dot4( R0, rpProjectionMatrixX );
	float projW = dot4( R0, rpProjectionMatrixW );

	// don't let the recip get near zero for polygons that cross the view plane
	projW = max( projW, 1.0 );

	// clamp the distance so the the deformations don't get too wacky near the view
	float magnitude = min( projX / projW, 0.02 );
	result.texcoord1 = float4( rpUser1.xyz * magnitude, 0.0 );

	// textures 2, 3 and 4 get the tangent / bitangent / normal in view space
	result.texcoord2 = float4( dot3( vTangent, rpModelViewMatrixX ), dot3( vBinormal, rpModelViewMatrixX ), dot3( vNormal, rpModelViewMatrixX ), 0.0 );
	result.texcoord3 = float4( dot3( vTangent, rpModelViewMatrixY ), dot3( vBinormal, rpModelViewMatrixY ), dot3( vNormal, rpModelViewMatrixY ), 0.0 );
	result.texcoord4 = float4( dot3( vTangent, rpModelViewMatrixZ ), dot3( vBinormal, rpModelViewMatrixZ ), dot3( vNormal, rpModelViewMatrixZ ), 0.0 );

	// texture 6 gets the vector to the viewer in tangent space
	float4 toViewer = rpLocalViewOrigin - vertex.position;
	result.texcoord6 = float4( dot3( vTangent, toViewer ), dot3( vBinormal, toViewer ), dot3( vNormal, toViewer ), 0.0 );
}
