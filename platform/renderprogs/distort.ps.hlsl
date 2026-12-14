/*
===========================================================================

Prey (2006) renderprog, translated from the ARB glprog "distort.vfp"
Original program: Copyright (C) 2006 Human Head Studios, Inc. (Prey SDK EULA applies)
Translation for KROOM-3 (RBDOOM-3-BFG derived renderer, GPL v3 for the surrounding framework).

vertexParm N -> rpUser(N), fragmentParm N -> rpUser(8+N), fragmentMap N -> samp(N)

===========================================================================
*/

#include "renderprogs/global.inc.hlsl"

// *INDENT-OFF*
uniform sampler2D samp0 : register(s0); // texture 0 is _currentRender
uniform sampler2D samp1 : register(s1); // texture 1 is the normal map

struct PS_IN {
	float4 position		: VPOS;
	float4 texcoord0	: TEXCOORD0_centroid;
	float4 texcoord1	: TEXCOORD1_centroid;
	float4 texcoord2	: TEXCOORD2_centroid;
	float4 texcoord3	: TEXCOORD3_centroid;
	float4 texcoord4	: TEXCOORD4_centroid;
	float4 texcoord6	: TEXCOORD6_centroid;
};

struct PS_OUT {
	float4 color : COLOR;
};
// *INDENT-ON*

void main( PS_IN fragment, out PS_OUT result )
{
	// load the normal map and convert to -1 to 1 range, only the xy offset is used
	float4 bump = tex2D( samp1, fragment.texcoord0.xy ) * 2.0 - 1.0;
	float3 localNormal = float3( bump.wy, 0.0 );

	// normalize the direction to the viewer
	float3 toViewer = normalize( fragment.texcoord6.xyz );

	float3 globalNormal;
	globalNormal.x = dot3( localNormal, fragment.texcoord2 );
	globalNormal.y = dot3( localNormal, fragment.texcoord3 );
	globalNormal.z = dot3( localNormal, fragment.texcoord4 );
	globalNormal *= toViewer.z;

	// calculate the screen texcoord in the 0.0 to 1.0 range
	float2 screenTexCoord = vposToScreenPosTexCoord( fragment.position.xy );

	// offset by the scaled globalNormal and clamp it to 0.0 - 1.0
	screenTexCoord = saturate( globalNormal.xy * fragment.texcoord1.xy + screenTexCoord );

	result.color = float4( tex2D( samp0, screenTexCoord ).xyz, 1.0 );
}
