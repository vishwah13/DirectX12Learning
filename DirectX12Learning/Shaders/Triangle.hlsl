cbuffer FrameConstants : register(b0)
{
    float4x4 mvp;
    uint textureIndex;
};

SamplerState gSampler : register(s0);

struct VSInput
{
    float3 position : POSITION;
    float2 uv : TEXCOORD;
};

struct VSOutput
{
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
};

VSOutput VSMain(VSInput input)
{
    VSOutput output;
    output.position = mul(mvp, float4(input.position, 1.0f));
    output.uv = input.uv;
    return output;
}

float4 PSMain(VSOutput input) : SV_Target0
{
    Texture2D tex = ResourceDescriptorHeap[textureIndex]; // need to try this ResourceDescriptorHeap[NonUniformResourceIndex(textureIndex)]
    return tex.Sample(gSampler, input.uv);
}