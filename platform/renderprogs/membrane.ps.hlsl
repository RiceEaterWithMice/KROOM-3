/*
===========================================================================

Prey (2006) renderprog, translated from the ARB glprog "membrane.vfp"
Original program: Copyright (C) 2006 Human Head Studios, Inc. (Prey SDK EULA applies)
Translation for KROOM-3 (RBDOOM-3-BFG derived renderer, GPL v3 for the surrounding framework).

vertexParm N -> rpUser(N), fragmentParm N -> rpUser(8+N), fragmentMap N -> samp(N)

===========================================================================
*/

#include "renderprogs/global.inc.hlsl"

// refraction / reflection membrane
//
// texture 1 is the normal map
// texture 2 is _currentRender
// texture 3 is the refraction color map
// texture 4 is the reflection color map

// *INDENT-OFF*
uniform float4 rpUser8  : register(c136); // fragmentParm 0: refraction color, a = opacity
uniform float4 rpUser9  : register(c137); // fragmentParm 1: reflection color
uniform float4 rpUser10 : register(c138); // fragmentParm 2: x = fresnel power

uniform sampler2D samp1 : register(s1);
uniform sampler2D samp2 : register(s2);
uniform sampler2D samp3 : register(s3);
uniform sampler2D samp4 : register(s4);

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
	// load the normal map and rebuild z
	float4 bump = tex2D( samp1, fragment.texcoord0.xy ) * 2.0 - 1.0;
	float3 localNormal = float3( bump.wy, 0.0 );
	localNormal.z = sqrt( max( 1.0 - dot3( localNormal, localNormal ), 0.0 ) );

	// transform the surface normal by the tangent space to global transform
	float3 globalNormal;
	globalNormal.x = dot3( localNormal, fragment.texcoord2 );
	globalNormal.y = dot3( localNormal, fragment.texcoord3 );
	globalNormal.z = dot3( localNormal, fragment.texcoord4 );
	globalNormal = normalize( globalNormal );

	float3 globalEye = normalize( fragment.texcoord1.xyz );

	// fresnel
	float fresnel = pow( 1.0 - dot3( globalEye, globalNormal ), rpUser10.x );

	float2 screenTexCoord = vposToScreenPosTexCoord( fragment.position.xy );
	screenTexCoord = saturate( globalNormal.xy * fragment.texcoord6.xy + screenTexCoord );

	float4 screen = tex2D( samp2, screenTexCoord );

	float4 refracted = tex2D( samp3, fragment.texcoord0.xy ) * rpUser8;
	float4 reflected = tex2D( samp4, fragment.texcoord0.xy ) * rpUser9;

	// lerp refract and reflect, then blend over the screen by the membrane opacity
	float4 membrane = lerp( refracted, reflected, fresnel );
	result.color = lerp( screen, membrane, membrane.w );
}
