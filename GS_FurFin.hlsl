struct GS_IN
{
    float4 pos : SV_POSITION0;
    float2 uv : TEXCOORD0;
    float3 normal : NORMAL0;
};
struct GS_OUT
{
    float4 pos : SV_POSITION;
    float2 uv : TEXCOORD0;
    float3 normal : NORMAL0;
    float4 color : TEXCOORD3;		// rgb:明るさ a:描画の種類(0=地肌 1=フィンのみ 3=併用時のフィン)
    float4 wPos : TEXCOORD1;
    float2 maskUV : TEXCOORD2;
};
cbuffer WVP : register(b0)
{
    float4x4 world;
    float4x4 view;
    float4x4 proj;
    float4 furParam;			// x:モード(0=フィンのみ 1=シェルと併用) y:毛の長さ z:垂れ下がり量 w:マスクUV倍率
};

// 頂点1つぶんをワールド・ビュー・プロジェクション変換して作る
GS_OUT MakeVertex(float3 p, float2 uv, float3 n, float shade, float a, float2 maskUV)
{
    GS_OUT vtx = (GS_OUT) 0;
    vtx.wPos = mul(float4(p, 1.0f), world);
    vtx.pos = mul(vtx.wPos, view);
    vtx.pos = mul(vtx.pos, proj);
    vtx.uv = uv;
    vtx.normal = normalize(mul(n, (float3x3) world));
    vtx.color = float4(shade, shade, shade, a);
    vtx.maskUV = maskUV;
    return vtx;
}

[maxvertexcount(7)]
void main(
	triangle GS_IN input[3],
	inout TriangleStream<GS_OUT> output
)
{
    const float rootShade = 0.75f;	// 根元の明るさ(シェル法の根元と同じ)
    const float tipShade = 1.0f;	// 毛先の明るさ

    // --- 元になる三角形(地肌)。シェルと併用するときはシェル側が描くので省略 ---
    if (furParam.x < 0.5f)
    {
        for (uint i = 0; i < 3; i++)
        {
            output.Append(MakeVertex(input[i].pos.xyz, input[i].uv, input[i].normal,
                                     rootShade, 0.0f, float2(0.0f, 0.0f)));
        }
        output.RestartStrip();
    }

    // --- フィン(頂点0 と 辺1-2の中点を結ぶ線から、法線方向に立ち上がる板) ---
    float3 n0 = normalize(input[0].normal);
    float3 nm = normalize(input[1].normal + input[2].normal);
    float3 p0 = input[0].pos.xyz;
    float3 pm = (input[1].pos.xyz + input[2].pos.xyz) * 0.5f;
    float2 uv0 = input[0].uv;
    float2 uvm = (input[1].uv + input[2].uv) * 0.5f;

    // 先端の位置(長さぶん押し出して垂らす)
    float3 t0 = p0 + n0 * furParam.y;
    float3 tm = pm + nm * furParam.y;
    t0.y -= furParam.z;
    tm.y -= furParam.z;

    // フィン用マスクは縦すじのテクスチャ。横方向は三角形ごとにずらし、縦方向は根元(1)→毛先(0)
    float s0 = (uv0.x + uv0.y) * furParam.w;
    float sm = (uvm.x + uvm.y) * furParam.w;
    float a = (furParam.x > 0.5f) ? 3.0f : 1.0f;

    output.Append(MakeVertex(p0, uv0, n0, rootShade, a, float2(s0, 1.0f)));
    output.Append(MakeVertex(pm, uvm, nm, rootShade, a, float2(sm, 1.0f)));
    output.Append(MakeVertex(t0, uv0, n0, tipShade, a, float2(s0, 0.0f)));
    output.Append(MakeVertex(tm, uvm, nm, tipShade, a, float2(sm, 0.0f)));
    output.RestartStrip();
}
