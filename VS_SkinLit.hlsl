// VS_SkinLit.hlsl : skinning VS for Model::Draw (bone matrices at b5), outputs same as VS_Object
// so PS_TexLit (with flashlight) can be used as-is.
struct VS_IN
{
	float3 pos        : POSITION0;
	float3 normal     : NORMAL0;
	float2 uv         : TEXCOORD0;
	int4   boneIndex  : BONEINDEX0;
	float4 boneWeight : BONEWEIGHT0;
};
struct VS_OUT
{
	float4 pos      : SV_POSITION0;
	float2 uv       : TEXCOORD0;
	float3 normal   : NORMAL0;
	float3 worldPos : TEXCOORD1;
};
cbuffer WVP : register(b0)
{
	float4x4 world;
	float4x4 view;
	float4x4 proj;
};
// Model.cpp uploads the matrices un-transposed (row-vector convention) -> row_major
cbuffer Bones : register(b5)
{
	row_major float4x4 bones[400];
};

VS_OUT main(VS_IN vin)
{
	VS_OUT vout;
	float4 p = float4(vin.pos, 1.0f);
	float3 n = vin.normal;
	float wsum = vin.boneWeight.x + vin.boneWeight.y + vin.boneWeight.z + vin.boneWeight.w;
	if (wsum > 0.0001f)
	{
		float4x4 m = bones[vin.boneIndex.x] * vin.boneWeight.x
		           + bones[vin.boneIndex.y] * vin.boneWeight.y
		           + bones[vin.boneIndex.z] * vin.boneWeight.z
		           + bones[vin.boneIndex.w] * vin.boneWeight.w;
		p = mul(p, m);
		n = mul(n, (float3x3)m);
	}
	p = mul(p, world);
	vout.worldPos = p.xyz;
	p = mul(p, view);
	vout.pos = mul(p, proj);
	vout.uv = vin.uv;
	vout.normal = mul(n, (float3x3)world);
	return vout;
}
