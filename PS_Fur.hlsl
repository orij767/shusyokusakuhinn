struct PS_IN
{
    float4 pos : SV_POSITION;
    float2 uv : TEXCOORD0;
    float3 normal : NORMAL0;
    float4 color : TEXCOORD3;		// a: 0=地肌 1=毛(マスクのみ) 2=併用時のシェル 3=併用時のフィン
    float4 wPos : TEXCOORD1;
    float2 maskUV : TEXCOORD2;
};
cbuffer Camera : register(b0)
{
    float4 camPos;
};
Texture2D tex : register(t0);
Texture2D furMask : register(t1);
Texture2D furMask2 : register(t2);
SamplerState samp : register(s0);

float4 main(PS_IN pin) : SV_TARGET
{
    float4 color = tex.Sample(samp, pin.uv);

    // テクスチャのサンプリングは分岐の外で行う(分岐の中だと勾配が取れずエラーになることがある)
    float mask1 = furMask.Sample(samp, pin.maskUV).r;
    float mask2 = furMask2.Sample(samp, pin.maskUV).r;

    float a = pin.color.a;
    if (a > 0.5f)
    {
        float mask = mask1;
        if (a > 1.5f)
        {
            float3 camVec = normalize(camPos.xyz - pin.wPos.xyz);
            float3 N = normalize(pin.normal);
            float d = dot(camVec, N);	// 正面から見るほど1、真横ほど0

            if (a > 2.5f)
                mask = mask2 * (1.0f - d);		// フィン: 真横から見たときに濃くなる
            else
                mask = mask1 * (d + 0.4f);		// シェル: 真横から見たときに薄くなる
        }
        if (mask < 0.5f)
            discard;
    }

    color.rgb *= pin.color.rgb;
    return color;
}
