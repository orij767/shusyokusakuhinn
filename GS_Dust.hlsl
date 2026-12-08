// GS_Dust.hlsl : 点1つを、カメラの方を向いた小さな四角(2つの三角形)に広げる
struct GS_IN
{
    float3 wp   : POSITION0;
    float  size : TEXCOORD0;
    float  tw   : TEXCOORD1;
};
struct GS_OUT
{
    float4 pos      : SV_POSITION0;
    float2 uv       : TEXCOORD0;
    float3 worldPos : TEXCOORD1;
    float  tw       : TEXCOORD2;
};
cbuffer DustCam : register(b0)
{
    float4x4 view;
    float4x4 proj;
    float4 camRight;   // xyz = カメラの右
    float4 camUp;      // xyz = カメラの上
};
[maxvertexcount(4)]
void main(point GS_IN p[1], inout TriangleStream<GS_OUT> stream)
{
    const float2 c[4] = { float2(-1, -1), float2(-1, 1), float2(1, -1), float2(1, 1) };
    [unroll] for (int i = 0; i < 4; ++i)
    {
        GS_OUT o;
        float3 w = p[0].wp + (camRight.xyz * c[i].x + camUp.xyz * c[i].y) * p[0].size;
        o.worldPos = p[0].wp;
        o.pos = mul(mul(float4(w, 1.0f), view), proj);
        o.uv = c[i];
        o.tw = p[0].tw;
        stream.Append(o);
    }
}
