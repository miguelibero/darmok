#include <darmok.inc.slang>

// Generic signed distance field shader, used for text and any other shape
// stored as a distance field texture.
// The distance is normalized so that 0.5 is the shape edge, values above are
// inside the shape and values below are outside of it.

// texture channel that holds the distance
#ifndef DARMOK_SDF_CHANNEL
#define DARMOK_SDF_CHANNEL a
#endif

uniform float4 u_sdfParams;
// color of the border, the shape fill color comes from the vertex color
uniform float4 u_sdfBorderColor;

// border width in distance field units: 0 disables the border,
// 0.5 reaches the end of the distance field range
#define u_sdfBorderWidth u_sdfParams.x

uniform Texture2D s_texColor;
SamplerState samplerState;

struct VSInput
{
    float2 a_position : POSITION;

    [DarmokVertexNormalize]
    float4 a_color0 : COLOR0;

    float2 a_texcoord0 : TEXCOORD0;
};

struct VSOutput
{
    float4 position : SV_Position;
    float4 v_color0 : COLOR0;

    float2 v_texcoord0 : TEXCOORD0;
};

[shader("vertex")]
VSOutput vert(VSInput IN)
{
    VSOutput OUT;
    OUT.position = bgfxMul(u_modelViewProj, float4(IN.a_position.xy, 0.0, 1.0));
    OUT.v_texcoord0 = IN.a_texcoord0;
    OUT.v_color0 = IN.a_color0;
    return OUT;
}

[shader("fragment")]
float4 frag(VSOutput IN) : SV_Target
{
    float dist = s_texColor.Sample(samplerState, IN.v_texcoord0).DARMOK_SDF_CHANNEL;
    float aa = max(fwidth(dist) * 0.75, 0.0001);
    float borderWidth = clamp(u_sdfBorderWidth, 0.0, 0.5);

    float inner = smoothstep(0.5 - aa, 0.5 + aa, dist);
    float outer = smoothstep(0.5 - borderWidth - aa, 0.5 - borderWidth + aa, dist);

    float4 fillColor = IN.v_color0;
    float4 color;
    color.rgb = lerp(u_sdfBorderColor.rgb, fillColor.rgb, inner);
    color.a = outer * lerp(u_sdfBorderColor.a, fillColor.a, inner);
    return color;
}
