// The three passes of SMAA 1x for anti_aliasing.cpp. compile.ps1 compiles them into headers/smaa/shaders.h.

// 1 / width, 1 / height, width, height of the picture
float4 metrics : register(c0);

#define SMAA_RT_METRICS metrics
#define SMAA_HLSL_3
#define SMAA_PRESET_ULTRA
#include "SMAA.hlsl"

sampler2D picture : register(s0);
sampler2D edges : register(s0);
sampler2D areas : register(s1);
sampler2D searches : register(s2);
sampler2D weights : register(s1);

// Direct3D 9 puts a pixel's centre at whole coordinates, half a pixel off the texture's
float4 place(float4 position) {
    return float4(position.xy + float2(-metrics.x, metrics.y), 0.0, 1.0);
}

float2 texcoordOf(float4 position) {
    return position.xy * float2(0.5, -0.5) + 0.5;
}

void edgesVertex(float4 position : POSITION, out float4 placed : POSITION, out float2 texcoord : TEXCOORD0, out float4 offset[3] : TEXCOORD1) {
    placed = place(position);
    texcoord = texcoordOf(position);
    SMAAEdgeDetectionVS(texcoord, offset);
}

float4 edgesPixel(float2 texcoord : TEXCOORD0, float4 offset[3] : TEXCOORD1) : COLOR {
    return float4(SMAAColorEdgeDetectionPS(texcoord, offset, picture), 0.0, 0.0);
}

void weightsVertex(float4 position : POSITION, out float4 placed : POSITION, out float2 texcoord : TEXCOORD0, out float2 pixel : TEXCOORD1,
                   out float4 offset[3] : TEXCOORD2) {
    placed = place(position);
    texcoord = texcoordOf(position);
    SMAABlendingWeightCalculationVS(texcoord, pixel, offset);
}

float4 weightsPixel(float2 texcoord : TEXCOORD0, float2 pixel : TEXCOORD1, float4 offset[3] : TEXCOORD2) : COLOR {
    return SMAABlendingWeightCalculationPS(texcoord, pixel, offset, edges, areas, searches, 0.0);
}

void blendVertex(float4 position : POSITION, out float4 placed : POSITION, out float2 texcoord : TEXCOORD0, out float4 offset : TEXCOORD1) {
    placed = place(position);
    texcoord = texcoordOf(position);
    SMAANeighborhoodBlendingVS(texcoord, offset);
}

float4 blendPixel(float2 texcoord : TEXCOORD0, float4 offset : TEXCOORD1) : COLOR {
    // a pixel without an edge keeps the back buffer's exact value instead of a copy through the sRGB conversion
    float4 weight = float4(tex2D(weights, offset.xy).a, tex2D(weights, offset.zw).g, tex2D(weights, texcoord).zx);
    clip(dot(weight, 1.0) - 1e-5);
    return SMAANeighborhoodBlendingPS(texcoord, offset, picture, weights);
}
