// PS_DebugSolid.hlsl
// テクスチャもライティングも完全に無視して、常にマゼンタで塗りつぶすだけの
// 切り分け専用シェーダー。
// これに差し替えても画面が真っ黒のままなら、
//   → モデルが読み込めていない/描画命令(Draw)が届いていない
// マゼンタの形が見えたなら、
//   → 描画自体はできていて、原因はテクスチャ or ライティング側

struct PS_IN
{
	float4 pos    : SV_POSITION0;
	float2 uv     : TEXCOORD0;
	float3 normal : NORMAL0;
};

float4 main(PS_IN pin) : SV_TARGET
{
	return float4(1.0f, 0.0f, 1.0f, 1.0f); // マゼンタ固定
}
