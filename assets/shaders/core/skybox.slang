#include <darmok.inc.slang>

struct VSInput
{
    float3 a_position : POSITION;
};

struct VSOutput
{
    float4 position : SV_Position;
    float3 v_texcoord0 : TEXCOORD0;
};

uniform TextureCube<float4> s_texColor : register(t1);
uniform SamplerState s_texColorState : register(s1);

[shader("vertex")]
VSOutput vert(VSInput IN)
{    
    VSOutput OUT;

	// As a direction, the vertex ignores view translation while retaining camera rotation.
	float4 pos = mul(u_viewProj, float4(IN.a_position, 0.0));

	OUT.position = float4(pos.xy, pos.w, pos.w);
	OUT.v_texcoord0 = getCubeMapCoordinates(IN.a_position);

	return OUT;
}

[shader("fragment")]
float4 frag(VSOutput IN) : SV_Target
{
    discardIfHiddenBySceneDepth(IN.position.xyz);
    return s_texColor.Sample(
        s_texColorState,
        IN.v_texcoord0);
}

