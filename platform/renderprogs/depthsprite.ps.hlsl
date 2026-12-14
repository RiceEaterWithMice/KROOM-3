/*
===========================================================================

Prey (2006) renderprog, translated from the ARB glprog "depthsprite.vfp"
Original program: Copyright (C) 2006 Human Head Studios, Inc. (Prey SDK EULA applies)
Original coder: Toby Jones
Translation for KROOM-3 (RBDOOM-3-BFG derived renderer, GPL v3 for the surrounding framework).

fragmentParm N (material) -> rpUser(8+N), vertexParm N -> rpUser(N), fragmentMap N -> samp(N)

===========================================================================
*/

#include "renderprogs/global.inc.hlsl"


// *INDENT-OFF*
uniform sampler2D samp0 : register(s0); // color texture
uniform sampler2D samp2 : register(s2); // depth displacement texture

struct PS_IN {
	float4 position		: VPOS;
	float4 texcoord0	: TEXCOORD0_centroid;
	float4 color		: COLOR0;
};

struct PS_OUT {
	float4 color : COLOR;
	float depth : DEPTH;
};
// *INDENT-ON*

void main( PS_IN fragment, out PS_OUT result )
{
	const float scale = 0.003;

	float4 texColor = tex2D( samp0, fragment.texcoord0.xy );
	float4 depth = tex2D( samp2, fragment.texcoord0.xy );

	// the color is the texture color modulated by the vertex color
	result.color = texColor * fragment.color;

	// scale the depth bias, and add it to the original depth value
	// TODO (Human Head): the scale may want to be calculated per-pixel
	result.depth = fragment.position.z - depth.r * scale;
}
