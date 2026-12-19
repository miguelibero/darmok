#pragma once

// bgfx defined uniforms
uniform float4 u_viewRect;
uniform float4 u_viewTexel;
uniform float4x4 u_view;
uniform float4x4 u_invView;
uniform float4x4 u_proj;
uniform float4x4 u_invProj;
uniform float4x4 u_viewProj;
uniform float4x4 u_invViewProj;
uniform float4x4 u_model[32];
uniform float4x4 u_modelView;
uniform float4x4 u_modelViewProj;
uniform float4 u_alphaRef4;

// darmok defined uniforms
uniform float3x3 u_normalMatrix;
uniform float4 u_camPos;

#define u_hasSceneDepth uint(u_camPos.w) != 0

[__AttributeUsage(_AttributeTargets.Var)]
struct DarmokVertexNormalizeAttribute
{
};

[__AttributeUsage(_AttributeTargets.Var)]
struct DarmokVertexAsIntAttribute
{
};

#ifdef DARMOK_GLSL
// invert the matrix multiply in glsl because bgfx works that way
#define bgfxMul(M, v) mul(v, M)
#else
#define bgfxMul(M, v) mul(M, v)
#endif

float2 getFramebufferCoordinates(float2 coords)
{
#ifdef DARMOK_GLSL
    coords.y = 1.0 - coords.y;
#endif
    return coords;
}

inline bool getBitfieldValue(float field, int pos)
{
    return ((uint(field) & (1u << pos)) != 0u);
}

inline float setBitfieldValue(float field, int pos, bool value)
{
    uint bits = uint(field);
    uint mask = 1u << pos;

    bits = value
        ? (bits | mask)
        : (bits & ~mask);

    return float(bits);
}

float3 screenToNdc(float3 screenPosition)
{
    float2 uv = (screenPosition.xy - u_viewRect.xy) / u_viewRect.zw;
#ifdef DARMOK_GLSL
    float2 ndcXY = uv * 2.0 - 1.0;
    float ndcZ = screenPosition.z * 2.0 - 1.0;
#else
    float2 ndcXY = float2(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0);
    float ndcZ = screenPosition.z;
#endif
    return float3(ndcXY, ndcZ);
}

// from screen coordinates (gl_FragCoord) to eye space
float4 screen2Eye(float4 coord)
{
    float3 ndc = screenToNdc(coord.xyz);

    // https://stackoverflow.com/a/16597492/862300
    float4 eye = bgfxMul(u_invProj, float4(ndc, 1.0));
    eye = eye / eye.w;
    return eye;
}

// depth from screen coordinates (gl_FragCoord.z) to eye space
// same as screen2Eye(vec4(0, 0, depth, 1)).z but slightly faster
// (!) this assumes a perspective projection as created by bx::mtxProj
// for a left-handed coordinate system
float screen2EyeDepth(float depth, float near, float far)
{
#ifdef DARMOK_GLSL
    float ndc = 2.0 * depth - 1.0;
    // ndc = (eye * (far + near) / (far - near) - 2 * (far * near) / (far - near)) / eye
    float eye = 2.0 * far * near / (far + near + ndc * (near - far));
#else
    float ndc = depth;
    // ndc = (eye * far / (far - near) - (far * near) / (far - near)) / eye
    float eye = far * near / (far + ndc * (near - far));
#endif
    return eye;
}

// Gram-Schmidt orthogonalization of the tangent against the normal
// degenerate tangents (zero length, e.g. from meshes with degenerate uvs)
// would produce NaNs, so an arbitrary perpendicular vector is used instead
float3 orthogonalTangent(float3 normal, float3 tangent)
{
    tangent = tangent - normal * dot(normal, tangent);
    if(dot(tangent, tangent) < 1e-8)
    {
        float3 axis = abs(normal.y) < 0.99 ? float3(0.0, 1.0, 0.0) : float3(1.0, 0.0, 0.0);
        tangent = cross(axis, normal);
    }
    return normalize(tangent);
}

// handedness of the tangent space: -1 when the bitangent is mirrored
// compared to cross(normal, tangent), as happens with mirrored uvs
float tangentHandedness(float3 normal, float3 tangent, float3 bitangent)
{
    return dot(cross(normal, tangent), bitangent) < 0.0 ? -1.0 : 1.0;
}

// convert normal from tangent space to space of normal_ref and tangent_ref
// tangent_ref.w is the handedness
float3 convertTangentNormal(float3 normal_ref, float4 tangent_ref, float3 normal)
{
    float3 bitangent = cross(normal_ref, tangent_ref.xyz) * tangent_ref.w;
    float3x3 TBN = transpose(float3x3(normalize(tangent_ref.xyz), normalize(bitangent), normalize(normal_ref)));
    return normalize(mul(TBN, normal));
}

// compress viewspace normal into two components
// spheremap transform used by Cry Engine 3
// https://aras-p.info/texts/CompactNormalStorage.html#method04spheremap
// must be viewspace so we can hide z-pole
// both (0,0,1) and (0,0,-1) have the same encoding
// the original implementation always decoded to (0,0,1)
// changed it to return normals pointing towards the camera for
// a left-handed coordinate system

float2 packNormal(float3 normal)
{
    float f = sqrt(max(8.0 * -normal.z + 8.0, 1e-4));
    return normal.xy / f + 0.5;
}

float3 unpackNormal(float2 encoded)
{
    float2 fenc = encoded * 4.0 - 2.0;
    float f = dot(fenc, fenc);
    float g = sqrt(1.0 - f * 0.25);
    return float3(fenc * g, -(1.0 - f * 0.5));
}

uniform Texture2D<float> s_sceneDepth : register(t15);

void discardIfHiddenBySceneDepth(float3 fragCoord)
{
    if(u_hasSceneDepth)
    {
        float sceneDepth = s_sceneDepth.Load(int3(int2(fragCoord.xy), 0));
        if (fragCoord.z > sceneDepth)
        {
            discard;
        }
    }
}
