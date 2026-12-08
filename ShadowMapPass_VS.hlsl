// ============================================================================
// ShadowMapPass.hlsl
// 懐中電灯(スポットライト)視点からのシャドウマップ生成パス
// ----------------------------------------------------------------------------
// ・R32_FLOAT または D24_UNORM_S8 の深度専用テクスチャに描画する想定
// ・カリングはFrontFace(表面)をカリングしてPeter-panning/シャドウアクネを
//   軽減する運用にすると安定しやすい(ラスタライザステート側で設定)
// ============================================================================

cbuffer LightViewProjCB : register(b0)
{
	matrix g_LightViewProj; // ライト(懐中電灯)から見たView*Projection行列
};

cbuffer WorldCB : register(b1)
{
	matrix g_World;
};

struct VSInput
{
	float3 Position : POSITION;
};

struct VSOutput
{
	float4 PositionCS : SV_POSITION;
};

VSOutput VSMain(VSInput input)
{
	VSOutput output;
	float4 worldPos = mul(float4(input.Position, 1.0f), g_World);
	output.PositionCS = mul(worldPos, g_LightViewProj);
  
	return output;
}

// 深度専用パスなのでピクセルシェーダーは不要(nullPSでも可)。
// アルファテスト付きオブジェクト(草・フェンス等)を扱う場合のみ、
// テクスチャのアルファをclipするPSを別途用意する。
//void PSMain(VSOutput input)
//{
	// 何も書かない = 深度バッファのみ更新される
//}
