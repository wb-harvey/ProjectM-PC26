// Uniforms
float3 iResolution;
float4 durationParams;
float2 timeParams;
int4 iRandStatic;
int4 iRandFrame;
float3 iBeatValues;
float3 iBeatAttValues;

#define iProgressLinear durationParams.x
#define iProgressCosine durationParams.y
#define iProgressBicubic durationParams.z
#define iTransitionDuration durationParams.w

#define iTime timeParams.x
#define iTimeDelta timeParams.y

// The images of the old and the new preset
Texture2D iChannel0;
SamplerState iChannel0_state;
Texture2D iChannel1;
SamplerState iChannel1_state;

// These images have no mipmaps, so they can also be read in loops and branches.
float4 ReadOld(float2 uv)
{
    return iChannel0.SampleLevel(iChannel0_state, uv, 0.0);
}

float4 ReadNew(float2 uv)
{
    return iChannel1.SampleLevel(iChannel1_state, uv, 0.0);
}

// Unlike fmod(), the result has the sign of the divisor, as in GLSL.
float Modulo(float x, float y)
{
    return x - y * floor(x / y);
}
