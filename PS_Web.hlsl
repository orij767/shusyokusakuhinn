// PS_Web.hlsl : クモの巣(半透明の幕)。放射状の糸 + うずまきの糸を、一定間隔で並べて描く
struct PS_IN
{
    float4 pos : SV_POSITION0;
    float2 uv : TEXCOORD0;
    float3 normal : NORMAL0;
    float3 worldPos : TEXCOORD1;
#ifdef WEB_GS
    float layerId : TEXCOORD2;   // GS_Web が付ける「何枚目の層か」(1回の描画で3枚まとめて出すため)
#endif
};
cbuffer WebBuffer : register(b0)
{
    float4 webParams;    // x = 幅[m], y = 高さ[m], z = 乱数の種, w = 切断の進み(0..1)
    float4 webStyle;     // x = 時間, y = 濃さ, z = 通れない巣なら1, w = 予備
};
cbuffer FlashBuffer : register(b1)
{
    float4 flashPos;
    float4 flashDir;
    float4 flashColor;
};
#include "LightExtra.hlsli"

float Hash(float2 p)
{
    p = frac(p * float2(123.34f, 456.21f));
    p += dot(p, p + 45.32f);
    return frac(p.x * p.y);
}

// 線分までの距離
float SegDist(float2 p, float2 a, float2 b)
{
    float2 pa = p - a, ba = b - a;
    float h = saturate(dot(pa, ba) / max(dot(ba, ba), 1e-6f));
    return length(pa - ba * h);
}

// 糸の太さ(d = 糸までの距離[m], w = 太さ[m], px = 1ピクセルの大きさ[m])。遠くでも消えないよう太さに下限を付ける
float Strand(float d, float w, float px)
{
    float ww = max(w, px * 0.9f);
    return 1.0f - smoothstep(ww * 0.35f, ww * 1.1f, d);
}

// 1つの円網。p は中心からの位置[m]、R は半径。糸の間隔・たるみ・本数はばらつかせる
float OneWeb(float2 p, float R, float seed, float px)
{
    float r = length(p);
    float a = atan2(p.y, p.x);
    const float TWO_PI = 6.2831853f;
    float spokes = 8.0f + floor(frac(seed * 7.13f) * 6.0f);                 // 8〜13本
    float aw = a + 0.16f * sin(3.0f * a + seed * 9.0f) + 0.08f * sin(5.0f * a + seed * 4.0f);   // 糸の向きをゆがめる
    float sector = TWO_PI / spokes;
    float f = frac(aw / sector + 0.5f);
    float dSpoke = abs(f - 0.5f) * sector * r;
    float l1 = Strand(dSpoke, 0.0065f, px);
    // うずまきの糸: 糸と糸のあいだは内側へたるむ(カテナリー)
    float sagAmt = sin(3.14159265f * f) * 0.05f * R * saturate(r / R * 1.4f);
    float rr = r + sagAmt + 0.012f * R * sin(aw * 2.0f + seed * 5.0f);
    float gap = R * (0.075f + 0.04f * frac(seed * 3.7f));                   // 輪の間隔
    float ring = rr / gap + a / TWO_PI;
    float t = frac(ring);
    float dRing = min(t, 1.0f - t) * gap;
    float l2 = Strand(dRing, 0.0042f, px);
    float inside = 1.0f - smoothstep(R * 0.80f, R * 0.98f, r);
    float hub = smoothstep(R * 0.04f, R * 0.10f, r);                         // 中心は糸が集まって濃い
    float w = max(l1, l2 * hub) * inside + (1.0f - hub) * 0.85f * inside;
    return saturate(w);
}

// 巣のすき間に張られた、不規則な糸のからまり(クモの巣状)
float Tangle(float2 p, float2 id, float px)
{
    float w = 0.0f;
    [unroll]
    for (int i = 0; i < 5; ++i)
    {
        float s = (float)i + 1.0f;
        float2 a = (float2(Hash(id + s), Hash(id * 1.3f + s * 2.1f)) - 0.5f) * 2.6f;
        float2 b = (float2(Hash(id + s * 3.7f), Hash(id * 0.7f + s * 5.3f)) - 0.5f) * 2.6f;
        float2 mid = (a + b) * 0.5f + float2(0.0f, -0.10f);                // 真ん中がたれる
        float d = min(SegDist(p, a, mid), SegDist(p, mid, b));
        w = max(w, Strand(d, 0.0035f, px) * (0.55f + 0.45f * Hash(id + s)));
    }
    return w;
}


float Hash1(float x) { return frac(sin(x * 91.3458f) * 47453.5453f); }

// 天井いっぱいの円網。中心(ボスの出てくる所)に糸が集まり、外へ向かって何重にも広がる
float CeilingWeb(float2 uvp, float2 size, float seed, float px)
{
    float2 hs = size * 0.5f;
    float2 d = uvp - hs;
    float2 nd = d / hs;
    float rho = pow(pow(abs(nd.x), 4.0f) + pow(abs(nd.y), 4.0f), 0.25f);        // 四角に近い丸(部屋全体を覆う)
    float a = atan2(nd.y, nd.x);
    const float TWO_PI = 6.2831853f;
    float spokes = 22.0f;
    float aw = a + 0.07f * sin(3.0f * a + seed) + 0.05f * sin(7.0f * a + seed * 2.0f);
    float sector = TWO_PI / spokes;
    float f = frac(aw / sector + 0.5f);
    float rm = length(d);
    float l1 = Strand(abs(f - 0.5f) * sector * rm, 0.016f, px);
    // 中心から離れるほど太い糸(幹)は少なく、細い糸が間をうめる: 1本おきに太く
    float kSp = floor(aw / sector + 0.5f);
    l1 *= (frac(kSp * 0.5f) < 0.25f) ? 1.0f : 0.75f;
    float sagR = sin(3.14159265f * f) * 0.022f * saturate(rho * 1.6f);
    float gap = 0.052f + 0.018f * Hash1(kSp + seed);
    float rr = rho + sagR;
    float t = frac(rr / gap);
    float meanSize = 0.5f * (hs.x + hs.y);
    float l2 = Strand(min(t, 1.0f - t) * gap * meanSize, 0.008f, px);
    float core = 1.0f - smoothstep(0.03f, 0.06f, rho);
    float hubMask = smoothstep(0.04f, 0.09f, rho);
    float w = max(l1, l2 * hubMask);
    // 中心は糸が集まった繭のかたまり(まん中だけ暗い穴)
    float hole = 1.0f - smoothstep(0.018f, 0.03f, rho);
    w = max(w, core * 0.95f) * (1.0f - hole);
    // 外へ向かって: ところどころ大きく破れた穴(ボスが這った跡)
    float2 cell = floor(uvp / 2.6f);
    float hh = Hash(cell + seed * 1.3f);
    float2 cc = (cell + 0.5f + (float2(Hash(cell + 3.1f), Hash(cell + 7.7f)) - 0.5f) * 0.5f) * 2.6f;
    float holeR = 0.55f + 0.5f * Hash(cell + 9.9f);
    float tornMask = (hh > 0.83f && rho > 0.3f) ? smoothstep(holeR * 0.8f, holeR * 1.15f, length(uvp - cc)) : 1.0f;
    w *= tornMask;
    // ゆるいたるみの糸(円網の間を横切る)
    float2 pc = uvp / 3.1f; float2 id = floor(pc);
    float2 e0 = (float2(Hash(id + seed), Hash(id * 1.3f + 5.0f)) * 0.8f + 0.1f) * 3.1f + id * 3.1f;
    float2 e1 = (float2(Hash(id + seed + 4.4f), Hash(id * 0.7f + 2.2f)) * 0.8f + 0.1f) * 3.1f + (id + float2(1.0f, 0.0f)) * 3.1f;
    float2 em = (e0 + e1) * 0.5f - float2(0.0f, 0.0f);
    float crossD = min(SegDist(uvp, e0, em), SegDist(uvp, em, e1));
    w = max(w, Strand(crossD, 0.006f, px) * 0.7f * smoothstep(0.05f, 0.25f, rho));
    // 縁: 壁・天井の隅にくっついている部分を太く
    float edgeD = min(min(uvp.x, size.x - uvp.x), min(uvp.y, size.y - uvp.y));
    w = max(w, Strand(edgeD, 0.03f, px) * 0.9f);
    return saturate(w);
}

// 壁と天井の角から扇形に広がる巣。先端は不ぞろいで、糸の端がとがって伸びる
float CornerFan(float2 uvp, float2 size, float hubSide, float seed, float px)
{
    float2 hub = float2(hubSide > 0.5f ? size.x : 0.0f, size.y);
    float sx = hubSide > 0.5f ? -1.0f : 1.0f;
    float2 dd = float2((uvp.x - hub.x) * sx, hub.y - uvp.y);       // 角から見て右下方向がプラス
    if (dd.x < -0.01f || dd.y < -0.01f) return 0.0f;
    float2 nd = dd / size;
    float rho = length(nd);
    float theta = atan2(nd.y, nd.x);                               // 0〜PI/2
    const float QUARTER = 1.5707963f;
    float spokes = 9.0f;
    float u = theta / QUARTER * spokes;
    float k = floor(u);
    float f = frac(u);
    float rm = length(dd);
    float dS = min(f, 1.0f - f) * (QUARTER / spokes) * rm;
    // 糸ごとの先端(webの縁)の長さ。間は内側にたるむ
    float k0 = floor(u), k1 = k0 + 1.0f;
    float R0 = 0.55f + 0.45f * Hash1(k0 * 1.7f + seed), R1 = 0.55f + 0.45f * Hash1(k1 * 1.7f + seed);
    float edgeR = lerp(R0, R1, f) * (1.0f - 0.20f * sin(3.14159265f * f));
    float kn = floor(u + 0.5f);
    float Rn = 0.55f + 0.45f * Hash1(kn * 1.7f + seed);
    float tailR = Rn * (1.25f + 0.25f * Hash1(kn + 3.0f));
    float spoke = Strand(dS, 0.012f, px);
    float inWeb = 1.0f - smoothstep(edgeR - 0.03f, edgeR, rho);
    float tail = spoke * (1.0f - smoothstep(Rn, tailR, rho)) * 0.8f;          // 縁の先へ細く伸びる糸
    float sagR = sin(3.14159265f * f) * 0.05f * saturate(rho * 1.5f);
    float gap = 0.075f + 0.02f * Hash1(kn + seed * 0.3f);
    float t = frac((rho + sagR) / gap);
    float meanSize = 0.5f * (size.x + size.y);
    float ring = Strand(min(t, 1.0f - t) * gap * meanSize, 0.0065f, px);
    float hubMask = smoothstep(0.04f, 0.1f, rho);
    float w = max(spoke * inWeb, ring * inWeb * hubMask);
    w = max(w, (1.0f - hubMask) * 0.9f);                                       // 角の付け根は糸が集まって濃い
    w = max(w, tail);
    // 角にそった太い糸(天井の線と壁の線)
    float edgeLine = min(Strand(dd.y, 0.02f, px) * step(dd.x, size.x * edgeR), Strand(dd.x, 0.02f, px) * step(dd.y, size.y * edgeR));
    w = max(w, edgeLine * 0.9f);
    return saturate(w);
}

float BarrierWeb(PS_IN pin, float seed0, float layer, float px, float2 p, float2 uvp)
{
    float2 pp = p + 0.035f * float2(sin(p.y * 3.1f + seed0), cos(p.x * 2.7f + seed0 * 1.7f));   // 手で張ったような、ゆるいゆがみ
    const float T = 2.6f;                                                          // 網1枚の間隔
    float2 q = pp / T;
    float2 id = floor(q + 0.5f);
    float h = Hash(id + seed0);
    float2 lp = (q - id) * T + (float2(h, Hash(id * 1.7f + 3.0f + layer)) - 0.5f) * 0.6f;
    float web1 = OneWeb(lp, T * 0.62f, h, px);
    float2 q2 = (pp + float2(T * 0.5f, T * 0.5f)) / T;
    float2 id2 = floor(q2 + 0.5f);
    float h2 = Hash(id2 + seed0 + 7.0f);
    float web2 = OneWeb((q2 - id2) * T, T * 0.55f, h2, px);
    float tang = Tangle((q - id) * T, id + seed0, px);
    float w = saturate(max(max(web1, web2 * 0.85f), tang * 0.8f));

    // 壁・天井・床につながる太い糸: 縁から内側へ何本か伸びる
    float edgeDist = min(min(uvp.x, webParams.x - uvp.x), min(uvp.y, webParams.y - uvp.y));
    float anchors = 0.0f;
    [unroll]
    for (int k = 0; k < 4; ++k)
    {
        float t = ((float)k + 0.5f + 0.35f * Hash(float2((float)k, seed0))) / 4.0f;
        float2 a = float2(t * webParams.x, 0.0f);                       // 底(床)側の付け根
        float2 b = float2(webParams.x * (0.15f + 0.7f * Hash(float2(seed0, (float)k))), webParams.y * (0.25f + 0.2f * (float)k * 0.25f));
        anchors = max(anchors, Strand(SegDist(uvp, a, b), 0.011f, px));
        float2 c = float2(t * webParams.x, webParams.y);                // 上(天井)側の付け根
        float2 d = float2(webParams.x * (0.1f + 0.8f * Hash(float2((float)k, seed0 + 3.0f))), webParams.y * (0.55f + 0.2f * (float)k * 0.25f));
        anchors = max(anchors, Strand(SegDist(uvp, c, d), 0.011f, px));
    }
    float edgeThick = Strand(edgeDist, 0.016f, px);                     // 縁の太い糸(壁にくっついている部分)
    w = max(w, max(anchors * 0.9f, edgeThick * 0.85f));

    // 切れかけている時は、ところどころ消える
    float tear = webParams.w;
    float hole = Hash(floor(p * 3.0f) + 11.0f);
    w *= (hole > tear * 1.1f) ? 1.0f : 0.0f;

    // 縁はぼろぼろ・四角に見えないよう、ふちを大きなノイズで欠けさせる(上は天井にくっついているので残す)
    float2 cell = floor(uvp * 1.6f);
    float nz = Hash(cell + seed0) * 0.6f + Hash(floor(uvp * 3.7f) + seed0 + 2.0f) * 0.4f;
    float distSide = min(uvp.x, webParams.x - uvp.x);
    float distBot = uvp.y;
    float erode = min(distSide, distBot * 0.8f);
    w *= smoothstep(nz * 0.9f - 0.1f, nz * 0.9f + 0.25f, erode);
    // 上の縁から垂れる糸(ところどころ)
    float dang = Strand(abs(frac(uvp.x * 0.9f + Hash(floor(uvp.x * 0.9f) + seed0) * 0.5f) - 0.5f) / 0.9f, 0.006f, px) * step(0.55f, Hash(floor(uvp.x * 0.9f) + seed0 + 4.0f))
               * smoothstep(webParams.y * (0.35f + 0.3f * Hash(floor(uvp.x * 0.9f) + seed0 + 9.0f)), webParams.y, uvp.y);
    w = max(w, dang * 0.9f);
    float edgeY2 = smoothstep(0.0f, 0.02f, pin.uv.x) * smoothstep(0.0f, 0.02f, 1.0f - pin.uv.x) * smoothstep(0.0f, 0.03f, pin.uv.y);
    w *= edgeY2;
    return w;
}

float4 main(PS_IN pin) : SV_TARGET
{
#ifdef WEB_GS
    float layer = pin.layerId;
#else
    float layer = webStyle.w;
#endif
    float kind = webStyle.z;
    float seed0 = webParams.z + layer * 5.3f;
    float2 size = float2(webParams.x, webParams.y);
    float2 p = (pin.uv - float2(0.5f, 0.0f)) * size;                      // 左右中央・底が原点[m]
    float2 uvp = pin.uv * size;
    float px = length(float2(ddx(uvp.x), ddy(uvp.y))) * 0.7f + 0.0008f;
    float w;
    if (kind > 1.5f)       w = CeilingWeb(uvp, size, seed0, px);
    else if (kind > 0.5f)  w = CornerFan(uvp, size, webParams.w, seed0, px);
    else                   w = BarrierWeb(pin, seed0, layer, px, p, uvp);
    // 3枚重ねなので、後ろの層ほど薄く・別の位置に穴があく
    w *= (Hash(floor(uvp * 2.0f) + layer * 13.0f) > 0.12f) ? 1.0f : 0.0f;

    // ---- 色: 糸はほぼ透明で、光が当たるところだけ白く光る(横から見ると強く光る) ----
    float3 nn = normalize(pin.normal);
    float3 V = normalize(camPos.xyz - pin.worldPos);
    nn = (dot(nn, V) < 0.0f) ? -nn : nn;                                // 裏側から見ても同じ
    float sheen = pow(1.0f - saturate(dot(nn, V)), 2.0f);               // 糸は薄いので、斜めに見たとき光を拾う
    float3 lit = FlashLight(nn, pin.worldPos) * 1.6f + CloseLight(nn, pin.worldPos) * 1.0f + LampLight(nn, pin.worldPos) * 1.4f;
    float3 light = float3(0.03f, 0.03f, 0.035f) + lit * (0.65f + 0.9f * sheen);
    float3 col = float3(0.88f, 0.90f, 0.93f) * light + RimLight(nn, pin.worldPos, 0.6f);
    // つゆのきらめき(糸の上のところどころ)
    float bead = step(0.992f, Hash(floor(p * 70.0f) + seed0)) * step(0.35f, w);
    col += bead * lit * 2.5f;
    float alpha = saturate(w * webStyle.y * (0.40f + 0.30f * sheen + 0.45f * saturate(dot(lit, float3(0.33f, 0.33f, 0.33f)) * 1.5f)));
    alpha *= (layer > 0.5f) ? ((layer > 1.5f) ? 0.65f : 0.85f) : 1.0f;
    if (alpha < 0.01f) discard;
    return float4(Finish(col), alpha);
}
