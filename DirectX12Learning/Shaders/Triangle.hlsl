struct VSInput
{
    float3 position : POSITION;
    float3 color : COLOR;
};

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

VSOutput VSMain(VSInput input)
{
    VSOutput output;
    output.position = float4(input.position, 1.0f);
    output.color = input.color;
    return output;
}

float4 PSMain(VSOutput input) : SV_Target0
{
    return float4(input.color, 1.0f);
}