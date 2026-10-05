#pragma once

#include <cstdint>

namespace framegen {

// Direct3D 11 Shader Model 5.0 HLSL Shader for real-time temporal interpolation
inline constexpr const char* g_FrameGenShaderHLSL = R"hlsl(
cbuffer FrameGenConstants : register(b0)
{
    float2 g_resolution;          // Screen dimensions (e.g. 1080.0, 950.0)
    float2 g_invResolution;       // Inverse dimensions (1.0/w, 1.0/h)
    float  g_interpolationFactor; // 0.5f for x2, 0.333f / 0.667f for x3
    float  g_motionSensitivity;   // Gradient regularization factor (0.08f)
    float2 g_cursorPos;           // Screen cursor position (x, y) or (-1, -1)
    float  g_cursorRadius;        // Cursor protection radius (24.0f)
    float3 g_pad;                 // 16-byte boundary alignment padding
};

Texture2D<float4> g_texPrev : register(t0); // Prior frame F_{t-1}
Texture2D<float4> g_texCurr : register(t1); // Current frame F_t
SamplerState      g_sampler : register(s0); // Linear clamp sampler

struct VS_OUTPUT
{
    float4 pos : SV_POSITION;
    float2 uv  : TEXCOORD0;
};

// Fullscreen triangle vertex shader (0 vertex buffer overhead)
VS_OUTPUT VSMain(uint id : SV_VertexID)
{
    VS_OUTPUT output;
    output.uv = float2((id << 1) & 2, id & 2);
    output.pos = float4(output.uv * float2(2.0f, -2.0f) + float2(-1.0f, 1.0f), 0.0f, 1.0f);
    return output;
}

// ITU-R BT.709 perceived luminance
float GetLuminance(float3 c)
{
    return dot(c, float3(0.2126f, 0.7152f, 0.0722f));
}

float4 PSMain(VS_OUTPUT input) : SV_TARGET
{
    float2 uv = input.uv;
    float2 pixelPos = uv * g_resolution;

    // -------------------------------------------------------------
    // 1. MOUSE CURSOR PROTECTION (Zero Artifacts Guarantee)
    // -------------------------------------------------------------
    if (g_cursorPos.x >= 0.0f && g_cursorPos.y >= 0.0f)
    {
        float distToCursor = length(pixelPos - g_cursorPos);
        if (distToCursor <= g_cursorRadius)
        {
            // Within cursor bounding circle: present latest frame directly.
            // Eliminates ghosting/tearing/smearing of mouse cursor!
            return g_texCurr.SampleLevel(g_sampler, uv, 0);
        }
    }

    // -------------------------------------------------------------
    // 2. HUD & STATIC UI PROTECTION (Crosshair / Radar / Killfeed)
    // -------------------------------------------------------------
    // Screen center crosshair exclusion (32x32 center box)
    float2 centerOffset = abs(pixelPos - (g_resolution * 0.5f));
    bool isCrosshairZone = (centerOffset.x < 16.0f && centerOffset.y < 16.0f);

    float4 cPrevRaw = g_texPrev.SampleLevel(g_sampler, uv, 0);
    float4 cCurrRaw = g_texCurr.SampleLevel(g_sampler, uv, 0);

    // If pixel is static (HUD elements) or in crosshair zone, preserve original sharpness
    float temporalDiff = length(cPrevRaw.rgb - cCurrRaw.rgb);
    if (isCrosshairZone || temporalDiff < 0.015f)
    {
        return lerp(cPrevRaw, cCurrRaw, g_interpolationFactor);
    }

    // -------------------------------------------------------------
    // 3. FAST GRADIENT-BASED OPTICAL FLOW ESTIMATION
    // -------------------------------------------------------------
    // Sample spatial neighbors on Frame N for spatial derivatives (Ix, Iy)
    float2 dx = float2(g_invResolution.x, 0.0f);
    float2 dy = float2(0.0f, g_invResolution.y);

    float lumR = GetLuminance(g_texCurr.SampleLevel(g_sampler, uv + dx, 0).rgb);
    float lumL = GetLuminance(g_texCurr.SampleLevel(g_sampler, uv - dx, 0).rgb);
    float lumD = GetLuminance(g_texCurr.SampleLevel(g_sampler, uv + dy, 0).rgb);
    float lumU = GetLuminance(g_texCurr.SampleLevel(g_sampler, uv - dy, 0).rgb);

    float Ix = (lumR - lumL) * 0.5f;
    float Iy = (lumD - lumU) * 0.5f;
    float It = GetLuminance(cCurrRaw.rgb) - GetLuminance(cPrevRaw.rgb);

    // Regularized gradient velocity vector
    float gradMagSq = Ix * Ix + Iy * Iy + g_motionSensitivity;
    float2 velocity = - (It / gradMagSq) * float2(Ix, Iy);

    // Clamp maximum velocity to avoid extreme stretching on fast camera turns
    float maxVelocity = 0.05f; // Max 5% of screen width per frame
    float velLen = length(velocity);
    if (velLen > maxVelocity)
    {
        velocity = (velocity / velLen) * maxVelocity;
    }

    // -------------------------------------------------------------
    // 4. BIDIRECTIONAL MOTION COMPENSATION & WARPING
    // -------------------------------------------------------------
    float t = g_interpolationFactor;
    float2 uvPrevWarped = uv + velocity * t;
    float2 uvCurrWarped = uv - velocity * (1.0f - t);

    float4 samplePrev = g_texPrev.SampleLevel(g_sampler, uvPrevWarped, 0);
    float4 sampleCurr = g_texCurr.SampleLevel(g_sampler, uvCurrWarped, 0);

    // -------------------------------------------------------------
    // 5. PHOTOMETRIC CONSISTENCY & DISOCCLUSION GATING
    // -------------------------------------------------------------
    // If warped samples diverge significantly (occlusion/edge boundary),
    // fade smoothly to standard temporal blend to prevent ghosting.
    float disocclusion = length(samplePrev.rgb - sampleCurr.rgb);
    float weight = saturate(1.0f - disocclusion * 3.5f);

    float4 motionCompensated = lerp(samplePrev, sampleCurr, t);
    float4 fallbackBlend     = lerp(cPrevRaw, cCurrRaw, t);

    return lerp(fallbackBlend, motionCompensated, weight);
}
)hlsl";

// Constant buffer struct aligned to 16 bytes (size: 48 bytes)
struct alignas(16) FrameGenConstants
{
    float resolution[2];          // 8 bytes (offset 0)
    float invResolution[2];       // 8 bytes (offset 8)
    float interpolationFactor;    // 4 bytes (offset 16)
    float motionSensitivity;      // 4 bytes (offset 20)
    float cursorPos[2];           // 8 bytes (offset 24)
    float cursorRadius;           // 4 bytes (offset 32)
    float pad[3];                 // 12 bytes (offset 36, total 48 bytes)
};

static_assert(sizeof(FrameGenConstants) % 16 == 0, "FrameGenConstants must be 16-byte aligned");

} // namespace framegen
