/*
===========================================================================

Prey (2006) renderprog, translated from the ARB glprog "screeneffect.vfp"
Original program: Copyright (C) 2006 Human Head Studios, Inc. (Prey SDK EULA applies)
Translation for KROOM-3 (RBDOOM-3-BFG derived renderer, GPL v3 for the surrounding framework).

fragmentParm N (material) -> rpUser(8+N), vertexParm N -> rpUser(N), fragmentMap N -> samp(N)

===========================================================================
*/

#include "renderprogs/global.inc.hlsl"


// *INDENT-OFF*
uniform float4 rpUser8  : register(c136); // fragmentParm 0: x = blur size, y = blur strength, z = blur lerp
uniform float4 rpUser9  : register(c137); // fragmentParm 1: x = pre scale, y = pre bias
uniform float4 rpUser10 : register(c138); // fragmentParm 2: x = desaturation
uniform float4 rpUser11 : register(c139); // fragmentParm 3: x = contrast, y = contrast center
uniform float4 rpUser12 : register(c140); // fragmentParm 4: rgb = tint color, a = tint amount
uniform float4 rpUser13 : register(c141); // fragmentParm 5: post additive color

uniform sampler2D samp0 : register(s0); // texture 0 is _currentRender
uniform sampler2D samp2 : register(s2); // texture 2 is the effect mask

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

	const float blurSize = rpUser8.x;
	const float blurStrength = rpUser8.y;

	// 12 tap poisson disk blur
	float4 color = float4( 0.0, 0.0, 0.0, 0.0 );
	color += tex2D( samp0, pos + float2( -0.326212, -0.405805 ) * blurSize ) * blurStrength;
	color += tex2D( samp0, pos + float2( -0.840144, -0.073580 ) * blurSize ) * blurStrength;
	color += tex2D( samp0, pos + float2( -0.695914, 0.457137 ) * blurSize ) * blurStrength;
	color += tex2D( samp0, pos + float2( -0.203345, 0.620716 ) * blurSize ) * blurStrength;
	color += tex2D( samp0, pos + float2( 0.962340, -0.194983 ) * blurSize ) * blurStrength;
	color += tex2D( samp0, pos + float2( 0.473434, -0.480026 ) * blurSize ) * blurStrength;
	color += tex2D( samp0, pos + float2( 0.519456, 0.767022 ) * blurSize ) * blurStrength;
	color += tex2D( samp0, pos + float2( 0.185461, -0.893124 ) * blurSize ) * blurStrength;
	color += tex2D( samp0, pos + float2( 0.507431, 0.064425 ) * blurSize ) * blurStrength;
	color += tex2D( samp0, pos + float2( 0.896420, 0.412458 ) * blurSize ) * blurStrength;
	color += tex2D( samp0, pos + float2( -0.321940, -0.932615 ) * blurSize ) * blurStrength;
	color += tex2D( samp0, pos + float2( -0.791559, -0.597705 ) * blurSize ) * blurStrength;

	// unblurred center sample
	float4 center = tex2D( samp0, pos );

	// pre scale / bias
	color = saturate( color * rpUser9.x + rpUser9.y );

	// blur lerp
	color = lerp( color, center, rpUser8.z );

	// desaturate
	float4 luminance = float4( dot3( color.xyz, float3( 0.3, 0.5, 0.1 ) ) );
	color = lerp( luminance, color, rpUser10.x );

	// contrast around the contrast center
	color = lerp( float4( rpUser11.y ), color, rpUser11.x );

	// tint, weighted by luminance
	luminance *= rpUser12.a;
	color = lerp( color, rpUser12, luminance );

	// post scale and additive color
	color = color * 0.95 + rpUser13;

	// the mask blends between the effect and the untouched screen
	float4 mask = tex2D( samp2, fragment.texcoord0.xy );
	color = lerp( center, color, mask );

	result.color = float4( color.xyz, 1.0 );
}
