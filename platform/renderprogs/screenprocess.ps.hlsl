/*
===========================================================================

Prey (2006) renderprog, translated from the ARB glprog "screenprocess.vfp"
Original program: Copyright (C) 2006 Human Head Studios, Inc. (Prey SDK EULA applies)
Translation for KROOM-3 (RBDOOM-3-BFG derived renderer, GPL v3 for the surrounding framework).

fragmentParm N (material) -> rpUser(8+N), vertexParm N -> rpUser(N), fragmentMap N -> samp(N)

===========================================================================
*/

#include "renderprogs/global.inc.hlsl"


// *INDENT-OFF*
uniform float4 rpUser8  : register(c136); // fragmentParm 0: saturation
uniform float4 rpUser9  : register(c137); // fragmentParm 1: x = contrast, y = scale point
uniform float4 rpUser10 : register(c138); // fragmentParm 2: multiply
uniform float4 rpUser11 : register(c139); // fragmentParm 3: add / brightness

uniform sampler2D samp0 : register(s0); // texture 0 is _currentRender

struct PS_IN {
	float4 position		: VPOS;
	float4 texcoord0	: TEXCOORD0_centroid;
};

struct PS_OUT {
	float4 color : COLOR;
};
// *INDENT-ON*

void main( PS_IN fragment, out PS_OUT result )
{
	float2 screenTexCoord = vposToScreenPosTexCoord( fragment.position.xy );

	float4 color = tex2D( samp0, screenTexCoord );

	// saturation
	float4 luminance = float4( dot3( color.xyz, float3( 0.3, 0.5, 0.1 ) ) );
	color = lerp( luminance, color, rpUser8 );

	// contrast around the scale point
	color = lerp( float4( rpUser9.y ), color, rpUser9.x );

	// multiply and add
	color = color * rpUser10 + rpUser11;

	color.a = 0.2;
	result.color = color;
}
