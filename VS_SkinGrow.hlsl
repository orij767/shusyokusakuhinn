// VS_SkinGrow.hlsl : VS_SkinLit と同じスキニング + 「脚を頭蓋骨の中へ引っ込める」
//   吊るされている頭蓋骨クモは頭蓋骨だけに見せ、目覚めると脚が外へ伸びてくる。
//   脚のボーン(legMask が 1 のボーン)に付いている頂点だけを、頭蓋骨の中心へ縮める。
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
cbuffer Grow : register(b1)
{
	float4 growCenter;   // xyz = 頭蓋骨の中心(モデルの座標), w = 脚の伸び 0(引っ込んでいる)〜1(ふつう)
	float4 growParam;    // x = 引っ込めた脚を置く半径(頭蓋骨の内側)
	float4 legMask[100]; // ボーン i が脚なら legMask[i/4][i%4] = 1
};
cbuffer Bones : register(b5)
{
	row_major float4x4 bones[400];
};

float LegW(int i) { return legMask[i >> 2][i & 3]; }

VS_OUT main(VS_IN vin)
{
	VS_OUT vout;
	float4 p = float4(vin.pos, 1.0f);
	float3 n = vin.normal;
	float wsum = vin.boneWeight.x + vin.boneWeight.y + vin.boneWeight.z + vin.boneWeight.w;
	float leg = 0.0f;
	if (wsum > 0.0001f)
	{
		float4x4 m = bones[vin.boneIndex.x] * vin.boneWeight.x
		           + bones[vin.boneIndex.y] * vin.boneWeight.y
		           + bones[vin.boneIndex.z] * vin.boneWeight.z
		           + bones[vin.boneIndex.w] * vin.boneWeight.w;
		p = mul(p, m);
		n = mul(n, (float3x3)m);
		leg = (LegW(vin.boneIndex.x) * vin.boneWeight.x + LegW(vin.boneIndex.y) * vin.boneWeight.y
		     + LegW(vin.boneIndex.z) * vin.boneWeight.z + LegW(vin.boneIndex.w) * vin.boneWeight.w) / wsum;
	}
	// 脚: 中心からの距離を、伸び 0 のとき growParam.x まで縮める(根元から先へ順に出てくるように、遠い所ほど遅れて伸びる)
	float3 q = p.xyz - growCenter.xyz;
	float L = length(q);
	if (leg > 0.0f && L > growParam.x)
	{
		float g = saturate(growCenter.w);
		float tipK = saturate((L - growParam.x) / 0.6f);                 // 先のほう 0..1
		float gl = saturate((g - tipK * 0.35f) / 0.65f);                  // 先ほど遅れて伸びる
		float newL = growParam.x + (L - growParam.x) * gl;
		p.xyz = lerp(p.xyz, growCenter.xyz + q * (newL / L), leg);
	}
	p = mul(p, world);
	vout.worldPos = p.xyz;
	p = mul(p, view);
	vout.pos = mul(p, proj);
	vout.uv = vin.uv;
	vout.normal = mul(n, (float3x3)world);
	return vout;
}
