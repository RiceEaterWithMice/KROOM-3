/*
===========================================================================

Prey (2006) renderprog, translated from the ARB glprog "refraction.vfp"
Original program: Copyright (C) 2006 Human Head Studios, Inc. (Prey SDK EULA applies)
Translation for KROOM-3 (RBDOOM-3-BFG derived renderer, GPL v3 for the surrounding framework).

vertexParm N -> rpUser(N), fragmentParm N -> rpUser(8+N), fragmentMap N -> samp(N)

===========================================================================
*/

#include "renderprogs/global.inc.hlsl"

// texture 0 is the normal map texcoord
// texture 1 is the vector to the eye in global space
// textures 2, 3, 4 are the surface tangent / bitangent / normal in global space
// texture 6 is the deform magnitude scaled by the projection distance
//
// when rpEnableSkinning is set the vertex is skinned on the GPU

// *INDENT-OFF*
uniform float4 rpUser1 : register(c129); // vertexParm 1: deform magnitude (1.0 is reasonable, 2.0 is twice as wavy)

#if defined(USE_GPU_SKINNING)
uniform matrices_ubo { float4 matrices[408]; };
#endif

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

	float4 modelPosition = vertex.position;
	float3 normal = vNormal.xyz;
	float3 tangent = vTangent.xyz;
	float3 binormal = vBinormal;

#if defined(USE_GPU_SKINNING)
	BRANCH if( rpEnableSkinning.x > 0.0 )
	{
		// multiplying with 255.1 give us the same result and is faster than floor( w * 255 + 0.5 )
		const float w0 = vertex.color2.x;
		const float w1 = vertex.color2.y;
		const float w2 = vertex.color2.z;
		const float w3 = vertex.color2.w;

		float4 matX, matY, matZ;	// must be float4 for vec4
		int joint = int( vertex.color.x * 255.1 * 3.0 );
		matX = matrices[int( joint + 0 )] * w0;
		matY = matrices[int( joint + 1 )] * w0;
		matZ = matrices[int( joint + 2 )] * w0;

		joint = int( vertex.color.y * 255.1 * 3.0 );
		matX += matrices[int( joint + 0 )] * w1;
		matY += matrices[int( joint + 1 )] * w1;
		matZ += matrices[int( joint + 2 )] * w1;

		joint = int( vertex.color.z * 255.1 * 3.0 );
		matX += matrices[int( joint + 0 )] * w2;
		matY += matrices[int( joint + 1 )] * w2;
		matZ += matrices[int( joint + 2 )] * w2;

		joint = int( vertex.color.w * 255.1 * 3.0 );
		matX += matrices[int( joint + 0 )] * w3;
		matY += matrices[int( joint + 1 )] * w3;
		matZ += matrices[int( joint + 2 )] * w3;

		normal.x = dot3( matX, vNormal );
		normal.y = dot3( matY, vNormal );
		normal.z = dot3( matZ, vNormal );
		normal = normalize( normal );

		tangent.x = dot3( matX, vTangent );
		tangent.y = dot3( matY, vTangent );
		tangent.z = dot3( matZ, vTangent );
		tangent = normalize( tangent );

		binormal.x = dot3( matX, vBinormal );
		binormal.y = dot3( matY, vBinormal );
		binormal.z = dot3( matZ, vBinormal );
		binormal = normalize( binormal );

		modelPosition.x = dot4( matX, vertex.position );
		modelPosition.y = dot4( matY, vertex.position );
		modelPosition.z = dot4( matZ, vertex.position );
		modelPosition.w = 1.0;
	}
#endif

	result.position.x = dot4( modelPosition, rpMVPmatrixX );
	result.position.y = dot4( modelPosition, rpMVPmatrixY );
	result.position.z = dot4( modelPosition, rpMVPmatrixZ );
	result.position.w = dot4( modelPosition, rpMVPmatrixW );

	result.texcoord0 = float4( vertex.texcoord.xy, 0.0, 0.0 );

	// texture 1 is the vector to the eye in global coordinates
	float4 toEye = rpLocalViewOrigin - modelPosition;
	result.texcoord1 = float4( dot3( toEye, rpModelMatrixX ), dot3( toEye, rpModelMatrixY ), dot3( toEye, rpModelMatrixZ ), 0.0 );

	// textures 2, 3, 4 are the rows of the tangent space to global transform
	result.texcoord2 = float4( dot3( tangent, rpModelMatrixX ), dot3( binormal, rpModelMatrixX ), dot3( normal, rpModelMatrixX ), 0.0 );
	result.texcoord3 = float4( dot3( tangent, rpModelMatrixY ), dot3( binormal, rpModelMatrixY ), dot3( normal, rpModelMatrixY ), 0.0 );
	result.texcoord4 = float4( dot3( tangent, rpModelMatrixZ ), dot3( binormal, rpModelMatrixZ ), dot3( normal, rpModelMatrixZ ), 0.0 );

	// texture 6 takes the deform magnitude and scales it by the projection distance
	float4 R0 = float4( 1.0, 0.0, dot4( modelPosition, rpModelViewMatrixZ ), 1.0 );
	float projX = dot4( R0, rpProjectionMatrixX );
	float projW = dot4( R0, rpProjectionMatrixW );

	// don't let the recip get near zero for polygons that cross the view plane
	projW = max( projW, 1.0 );

	// clamp the distance so the the deformations don't get too wacky near the view
	float magnitude = min( projX / projW, 0.02 );
	result.texcoord6 = rpUser1 * magnitude;
}
