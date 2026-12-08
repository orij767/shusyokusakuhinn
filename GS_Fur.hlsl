
#define LAYER_NUM 12	// シェルの枚数(root=0 ... tip=LAYER_NUM-1)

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
    float4 color : TEXCOORD3;		// rgb:明るさ(根元は暗く) a:描画の種類(0=地肌 2=シェル 3=フィン)
    float4 wPos : TEXCOORD1;	// ワールド座標(PSで視線ベクトルを作るのに使う)
    float2 maskUV : TEXCOORD2;	// 毛マスク用のUV
};
cbuffer WVP : register(b0)
{
    float4x4 world;
    float4x4 view;
    float4x4 proj;
    float4 furParam;			// y:毛の長さ z:垂れ下がり量 w:マスクUV倍率  (x は未使用)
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

[maxvertexcount(3 * LAYER_NUM + 4)]
void main(
	triangle GS_IN input[3],
	inout TriangleStream<GS_OUT> output
)
{
    //--- シェル(1枚目は地肌) ---
    for (uint j = 0; j < LAYER_NUM; j++)
    {
        float h = (float) j / (float) (LAYER_NUM - 1);	// 0(根元)〜1(毛先)

        // 根元ほど暗くして陰影をつける
        float shade = lerp(0.75f, 1.0f, h);	// 根元0.75 → 毛先1.0
        float a = 2.0f;
        if (j == 0) a = 0.0f;

        for (uint i = 0; i < 3; i++)
        {
            float3 n = normalize(input[i].normal);

            // 法線方向に毛の長さぶん押し出し、先端ほど下に垂らす
            float3 p = input[i].pos.xyz + n * (furParam.y * h);
            p.y -= furParam.z * h * h;

            output.Append(MakeVertex(p, input[i].uv, n, shade, a, input[i].uv * furParam.w));
        }
        output.RestartStrip();
    }

    //--- フィン(頂点0 と 辺1-2の中点を結ぶ線から、法線方向に立ち上がる板) ---
    const float rootShade = 0.75f;	// 根元の明るさ(シェルの根元と同じ)
    const float tipShade = 1.0f;	// 毛先の明るさ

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

    output.Append(MakeVertex(p0, uv0, n0, rootShade, 3.0f, float2(s0, 1.0f)));
    output.Append(MakeVertex(pm, uvm, nm, rootShade, 3.0f, float2(sm, 1.0f)));
    output.Append(MakeVertex(t0, uv0, n0, tipShade, 3.0f, float2(s0, 0.0f)));
    output.Append(MakeVertex(tm, uvm, nm, tipShade, 3.0f, float2(sm, 0.0f)));
    output.RestartStrip();
}
