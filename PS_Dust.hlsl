// PS_Dust.hlsl : ほこりの粒。懐中電灯の光の中と、近くの灯りのそばでだけ光って見える(加算で重ねる)
struct PS_IN
{
    float4 pos      : SV_POSITION0;
    float2 uv       : TEXCOORD0;
    float3 worldPos : TEXCOORD1;
    float  tw       : TEXCOORD2;
};
cbuffer DustLight : register(b0)
{
    float4 flashPos;    // xyz, w = 懐中電灯 ON(1) / OFF(0)
    float4 flashDir;    // xyz, w = cos(外側の角度)
    float4 flashColor;  // rgb, w = 届く距離[m]
    float4 lampPos;     // いちばん近い灯り xyz, w = 届く距離
    float4 lampCol;     // rgb, w = 全体の濃さ
};
float4 main(PS_IN pin) : SV_TARGET
{
    float r2 = dot(pin.uv, pin.uv);
    if (r2 > 1.0f) discard;
    float soft = (1.0f - r2) * (1.0f - r2);
    float3 L = pin.worldPos - flashPos.xyz;
    float d = length(L);
    float cone = smoothstep(flashDir.w, flashDir.w + 0.08f, dot(L / max(d, 1e-4f), flashDir.xyz));
    float fall = saturate(1.0f - d / max(flashColor.w, 0.1f));
    float3 c = flashColor.rgb * cone * fall * fall * flashPos.w;
    float dl = length(pin.worldPos - lampPos.xyz);
    c += lampCol.rgb * pow(saturate(1.0f - dl / max(lampPos.w, 0.1f)), 3.0f) * 0.35f;
    float a = soft * pin.tw * lampCol.w;
    return float4(c * a, 0.0f);
}
