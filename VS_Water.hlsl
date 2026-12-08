struct VS_IN
{
    float3 pos : POSITION0;
    float2 uv : TEXCOORD0;
};

struct VS_OUT
{
    float4 pos : SV_POSITION;
    float3 worldPos : TEXCOORD0;
    float3 normal : TEXCOORD1;
    float2 uv : TEXCOORD2;
    float waveHeight : TEXCOORD3;
};

cbuffer WaterCB : register(b0)
{
    float4x4 world;
    float4x4 view;
    float4x4 proj;
    // x=time, yzw=camera position
    float4 timeCamera;
};

static const float PI = 3.14159265f;

// 複数方向のGerstner Waveと、その偏微分（接線・従法線）を同時に計算する
void AccumulateGerstnerWave(float2 xz, float2 direction, float wavelength,
                            float amplitude, float steepness, float speed, float time,
                            inout float3 pos, inout float3 tangent, inout float3 binormal)
{
    direction = normalize(direction);
    float k = 2.0f * PI / wavelength;
    float phase = k * dot(direction, xz) - speed * time;
    float c = cos(phase);
    float s = sin(phase);
    
    float q = steepness / (k * amplitude * 4.0f + 0.0001f);
    float wa = k * amplitude;

    // 位置の変位
    pos.x += direction.x * q * amplitude * c;
    pos.y += amplitude * s;
    pos.z += direction.y * q * amplitude * c;

    // 接線・従法線の計算用係数
    float sf = q * wa * s;
    float cf = wa * c;

    tangent.x -= direction.x * direction.x * sf;
    tangent.y += direction.x * cf;
    tangent.z -= direction.x * direction.y * sf;

    binormal.x -= direction.x * direction.y * sf;
    binormal.y += direction.y * cf;
    binormal.z -= direction.y * direction.y * sf;
}

VS_OUT main(VS_IN input)
{
    VS_OUT output;
    float time = timeCamera.x;
    float2 xz = input.pos.xz;

    float3 localPos = input.pos;
    
    // 初期状態の接線ベクトル（X軸方向）と従法線ベクトル（Z軸方向）
    float3 tangent = float3(1.0f, 0.0f, 0.0f);
    float3 binormal = float3(0.0f, 0.0f, 1.0f);

    // 4方向の波を合成
    AccumulateGerstnerWave(xz, float2(1.0f, 0.25f), 18.0f, 0.55f, 0.75f, 1.25f, time, localPos, tangent, binormal);
    AccumulateGerstnerWave(xz, float2(-0.35f, 1.0f), 11.0f, 0.30f, 0.65f, 1.65f, time, localPos, tangent, binormal);
    AccumulateGerstnerWave(xz, float2(0.8f, -0.7f), 6.0f, 0.12f, 0.45f, 2.2f, time, localPos, tangent, binormal);
    AccumulateGerstnerWave(xz, float2(-0.8f, -0.4f), 3.5f, 0.045f, 0.35f, 2.8f, time, localPos, tangent, binormal);

    // 外積から正確で滑らかな法線を算出
    float3 normal = normalize(cross(binormal, tangent));

    float4 wp = mul(float4(localPos, 1.0f), world);
    output.worldPos = wp.xyz;
    output.normal = mul(normal, (float3x3) world);
    output.pos = mul(wp, mul(view, proj));
    output.uv = input.uv * 12.0f;
    output.waveHeight = localPos.y - input.pos.y;

    return output;
}