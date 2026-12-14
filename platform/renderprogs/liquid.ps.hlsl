/*
===========================================================================

Prey (2006) renderprog, translated from the ARB glprog "liquid.vfp"
Original program: Copyright (C) 2006 Human Head Studios, Inc. (Prey SDK EULA applies)
Translation for KROOM-3 (RBDOOM-3-BFG derived renderer, GPL v3 for the surrounding framework).

vertexParm N -> rpUser(N), fragmentParm N -> rpUser(8+N), fragmentMap N -> samp(N)

===========================================================================
*/

#include "renderprogs/global.inc.hlsl"

// per-pixel reflection-refraction liquid
//
// texture 0 is the environment cube map
// texture 1 is the normal map
// texture 2 is _currentRender

// *INDENT-OFF*
uniform float4 rpUser8  : register(c136); // fragmentParm 0: x = fresnel power, y = scale, z = bias
uniform float4 rpUser9  : register(c137); // fragmentParm 1: refraction color
uniform float4 rpUser10 : register(c138); // fragmentParm 2: reflection color
uniform float4 rpUser11 : register(c139); // fragmentParm 3: texture scrolling

uniform samplerCUBE samp0 : register(s0);
uniform sampler2D samp1 : register(s1);
uniform sampler2D samp2 : register(s2);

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
	const float4 scroll = rpUser11;
	const float2 st = fragment.texcoord0.xy;

	// four scrolling octaves of the normal map
	float4 n0 = tex2D( samp1, ( 0.02 * scroll.xy + st ) * 0.9 );
	float4 n1 = tex2D( samp1, ( 0.1 * scroll.zy + st ) * 0.125 );
	float4 n2 = tex2D( samp1, ( -0.17 * scroll.wx + st ) * 0.5 );
	float4 n3 = tex2D( samp1, ( 0.2 * scroll.ww + st ) * 0.25 );

	float4 average = ( n0 + n1 + n2 + n3 ) * 0.25;

	// the original program scaled the xy part of the summed normal by 1.5
	float2 xy = average.wy * 2.0 - 1.0;
	float3 localNormal = float3( xy * 1.5, sqrt( max( 1.0 - dot( xy, xy ), 0.0 ) ) );

	// transform the surface normal by the tangent space to global transform
	float3 globalNormal;
	globalNormal.x = dot3( localNormal, fragment.texcoord2 );
	globalNormal.y = dot3( localNormal, fragment.texcoord3 );
	globalNormal.z = dot3( localNormal, fragment.texcoord4 );
	globalNormal = normalize( globalNormal );

	float3 globalEye = normalize( fragment.texcoord1.xyz );

	float eyeDotNormal = dot3( globalEye, globalNormal );

	// reflection vector for the environment map
	float3 reflectionVector = ( globalNormal * eyeDotNormal ) * 2.0 - globalEye;
	float4 reflection = texCUBE( samp0, reflectionVector );

	// fresnel
	float fresnel = pow( 1.0 - eyeDotNormal, rpUser8.x );
	fresnel = fresnel * rpUser8.y + rpUser8.z;

	float2 screenTexCoord = vposToScreenPosTexCoord( fragment.position.xy );
	screenTexCoord = saturate( globalNormal.xy * fragment.texcoord6.xy + screenTexCoord );

	float4 refraction = tex2D( samp2, screenTexCoord ) * rpUser9;
	reflection *= rpUser10;

	result.color = float4( lerp( refraction, reflection, fresnel ).xyz, 1.0 );
}
