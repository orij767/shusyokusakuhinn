struct VSOutput
{
    float4 PositionCS : SV_POSITION;
    float2 UV         : TEXCOORD0;
};

VSOutput VSMain(uint vertexID : SV_VertexID)
{
    VSOutput output;
    output.UV = float2((vertexID << 1) & 2, vertexID & 2);
    output.PositionCS = float4(output.UV * float2(2, -2) + float2(-1, 1), 0, 1);
    return output;
}
