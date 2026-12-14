/*
===========================================================================

Prey (2006) renderprog, translated from the ARB glprog "radialblur.vfp"
Original program: Copyright (C) 2006 Human Head Studios, Inc. (Prey SDK EULA applies)
Translation for KROOM-3 (RBDOOM-3-BFG derived renderer, GPL v3 for the surrounding framework).

vertexParm N -> rpUser(N), fragmentParm N -> rpUser(8+N), fragmentMap N -> samp(N)

===========================================================================
*/

#include "renderprogs/global.inc.hlsl"

// *INDENT-OFF*
uniform float4 rpUser8  : register(c136); // fragmentParm 0: x = blur step, y = blur strength, z = blur lerp
uniform float4 rpUser9  : register(c137); // fragmentParm 1: x = pre scale, y = pre bias
uniform float4 rpUser10 : register(c138); // fragmentParm 2: x = desaturation
uniform float4 rpUser11 : register(c139); // fragmentParm 3: x = contrast, y = contrast center
uniform float4 rpUser12 : register(c140); // fragmentParm 4: rgb = tint color, a = tint amount
uniform float4 rpUser13 : register(c141); // fragmentParm 5: post additive color

uniform sampler2D samp0 : register(s0); // texture 0 is _currentRender

struct PS_IN {
	float4 position		: VPOS;
	float4 texcoord0	: TEXCOORD0_centroid;
	float4 color		: COLOR0;
};

struct PS_OUT {
	float4 color : COLOR;
};
// *INDENT-ON*

void main( PS_IN fragment, out PS_OUT result )
{
	// screen texcoord in the 0.0 to 1.0 range
	float2 pos = vposToScreenPosTexCoord( fragment.position.xy );

	const float size = rpUser8.x;
	const float strength = rpUser8.y;

	const float2 center2 = float2( 0.5, 0.5 );
	float2 toCenter = pos - center2;
	float displace;

	// 8 taps zooming towards the screen center
	float4 color = float4( 0.0, 0.0, 0.0, 0.0 );
	displace = 1.0;
	color += tex2D( samp0, center2 + toCenter * displace ) * strength;
	displace = 1.0 - 1.0 * size;
	color += tex2D( samp0, center2 + toCenter * displace ) * strength;
	displace = 1.0 - 2.0 * size;
	color += tex2D( samp0, center2 + toCenter * displace ) * strength;
	displace = 1.0 - 3.0 * size;
	color += tex2D( samp0, center2 + toCenter * displace ) * strength;
	displace = 1.0 - 4.0 * size;
	color += tex2D( samp0, center2 + toCenter * displace ) * strength;
	displace = 1.0 - 5.0 * size;
	color += tex2D( samp0, center2 + toCenter * displace ) * strength;
	displace = 1.0 - 6.0 * size;
	color += tex2D( samp0, center2 + toCenter * displace ) * strength;
	displace = 1.0 - 7.0 * size;
	color += tex2D( samp0, center2 + toCenter * displace ) * strength;

	// unblurred sample
	float4 center = tex2D( samp0, pos );

	color = saturate( color * rpUser9.x + rpUser9.y );
	color = lerp( color, center, rpUser8.z );

	float4 luminance = float4( dot3( color.xyz, float3( 0.3, 0.5, 0.1 ) ) );
	color = lerp( luminance, color, rpUser10.x );
	color = lerp( float4( rpUser11.y ), color, rpUser11.x );

	luminance *= rpUser12.a;
	color = lerp( color, rpUser12, luminance );

	result.color = color * 0.95 + rpUser13;
}
