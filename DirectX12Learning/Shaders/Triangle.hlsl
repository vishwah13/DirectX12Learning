struct VSOutput
{
    float4 position : SV_Position;
    float3 color : COLOR0;
};

static const float2 kPositions[3] =
{
    float2(0.0f, 0.5f), // Top
    float2(0.5f, -0.5f), // Bottom-right
    float2(-0.5f, -0.5f), // Bottom-left
};

static const float3 kColor[3] =
{
    float3(1.0f, 0.2f, 0.2f), // Red
    float3(0.2f, 1.0f, 0.2f), // Green
    float3(0.2f, 0.4f, 1.0f), // Blue
};

VSOutput VSMain(uint vertexId : SV_VertexID)
{
    VSOutput output;
    output.position = float4(kPositions[vertexId], 0.0f, 1.0f);
    output.color = kColor[vertexId];
    return output;
}

float4 PSMain(VSOutput input) : SV_Target0
{
    return float4(input.color, 1.0f);
}