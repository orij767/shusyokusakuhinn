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
    float4 color : TEXCOORD3;		// rgb:明るさ(根元は暗く) a:描画の種類(0=地肌 1=シェルのみ 2=併用時のシェル)
    float4 wPos : TEXCOORD1;	// ワールド座標(PSで視線ベクトルを作るのに使う)
    float2 maskUV : TEXCOORD2;	// 毛マスク用のUV
};
cbuffer WVP : register(b0)
{
    float4x4 world;
    float4x4 view;
    float4x4 proj;
    float4 furParam;			// x:モード(0=シェルのみ 1=フィンと併用) y:毛の長さ z:垂れ下がり量 w:マスクUV倍率
};

[maxvertexcount(3 * LAYER_NUM)]
void main(
	triangle GS_IN input[3],
	inout TriangleStream<GS_OUT> output
)
{
    for (uint j = 0; j < LAYER_NUM; j++)
    {
        float h = (float) j / (float) (LAYER_NUM - 1);	// 0(根元)〜1(毛先)

        for (uint i = 0; i < 3; i++)
        {
            float3 n = normalize(input[i].normal);

            // 法線方向に毛の長さぶん押し出し、先端ほど下に垂らす
            float3 p = input[i].pos.xyz + n * (furParam.y * h);
            p.y -= furParam.z * h * h;

            GS_OUT vtx = (GS_OUT) 0;
            vtx.wPos = mul(float4(p, 1.0f), world);
            vtx.pos = mul(vtx.wPos, view);
            vtx.pos = mul(vtx.pos, proj);
            vtx.uv = input[i].uv;
            vtx.normal = normalize(mul(n, (float3x3) world));
            vtx.maskUV = input[i].uv * furParam.w;

            // 根元ほど暗くして陰影をつける
            float shade = lerp(0.75f, 1.0f, h);	// 根元0.75 → 毛先1.0
            float kind = 1.0f;					// 描画の種類(1=シェルのみ 2=併用時のシェル)
            if (furParam.x > 0.5f) kind = 2.0f;
            if (j == 0) kind = 0.0f;			// 0=地肌
            vtx.color = float4(shade, shade, shade, kind);

            output.Append(vtx);
        }
        output.RestartStrip();
    }
}
