// PS_Shadow.hlsl : 足元の丸い人影。円の内側は同じ濃さで、ふちだけ少しぼかす
struct PS_IN
{
	float4 pos      : SV_POSITION0;
	float2 uv       : TEXCOORD0;
	float3 normal   : NORMAL0;
	float3 worldPos : TEXCOORD1;
};
cbuffer ShadowColor : register(b0)
{
	float4 color;    // rgb = 影の色, a = 濃さ
	float4 foot;     // xy = 足元の xz, z = 半径[m], w = ふちのぼかし(半径に対する割合。0でくっきり)
};
float4 main(PS_IN pin) : SV_TARGET
{
	float d = length(pin.worldPos.xz - foot.xy) / max(foot.z, 1e-4f);
	float soft = max(foot.w, 0.02f);
	float a = 1.0f - smoothstep(1.0f - soft, 1.0f, d);
	clip(a - 0.001f);
	return float4(color.rgb, color.a * a);
}
