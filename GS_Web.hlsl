// GS_Web.hlsl : クモの巣の3枚の層を、1回の描画でまとめて出すジオメトリシェーダー
//   これまで: 巣1つにつき3回描画(CPU が3回ずつ行列を作って Draw)
//   これから: 巣1つにつき1回。三角形1つを、層ごとの行列(膨らみ・ずらし)で3つに増やす
struct GS_IN
{
    float3 pos : POSITION0;
    float3 normal : NORMAL0;
    float2 uv : TEXCOORD0;
};
struct GS_OUT
{
    float4 pos : SV_POSITION0;
    float2 uv : TEXCOORD0;
    float3 normal : NORMAL0;
    float3 worldPos : TEXCOORD1;
    float layerId : TEXCOORD2;
};
cbuffer WebLayers : register(b0)
{
    float4x4 layerWorld[3];   // 層ごとのワールド行列(CPU が作る。転置済み)
    float4x4 view;
    float4x4 proj;
};

[maxvertexcount(9)]
void main(triangle GS_IN tri[3], inout TriangleStream<GS_OUT> stream)
{
    [unroll] for (int l = 0; l < 3; ++l)
    {
        [unroll] for (int i = 0; i < 3; ++i)
        {
            GS_OUT o;
            float4 wp = mul(float4(tri[i].pos, 1.0f), layerWorld[l]);
            o.worldPos = wp.xyz;
            o.pos = mul(mul(wp, view), proj);
            o.uv = tri[i].uv;
            o.normal = normalize(mul(tri[i].normal, (float3x3)layerWorld[l]));
            o.layerId = (float)l;
            stream.Append(o);
        }
        stream.RestartStrip();
    }
}
