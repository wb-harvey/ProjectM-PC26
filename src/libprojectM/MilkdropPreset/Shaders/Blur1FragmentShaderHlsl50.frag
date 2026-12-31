Texture2D texture_sampler;
SamplerState texture_sampler_state;
float4 _c0; // source texsize (.xy), and inverse (.zw)
float4 _c1; // w1..w4
float4 _c2; // d1..d4
float4 _c3; // scale, bias, w_div, offset in source pixels

float4 main(float2 fragment_texture : TEXCOORD) : SV_Target
{
    // LONG HORIZ. PASS 1:
    #define srctexsize _c0
    #define w1 _c1.x
    #define w2 _c1.y
    #define w3 _c1.z
    #define w4 _c1.w
    #define d1 _c2.x
    #define d2 _c2.y
    #define d3 _c2.z
    #define d4 _c2.w
    #define fscale _c3.x
    #define fbias  _c3.y
    #define w_div  _c3.z

    // note: if you just take one sample at exactly uv.xy, you get an avg of 4
    // pixels.

    // + moves blur UP, LEFT by 1-pixel increments
    // Milkdrop always adds one pixel here, half of which only makes up for Direct3D 9 placing pixel centers
    // at the top left corner. Here, the first blur level must not be moved to end up in the same place.
    float2 uv2 = fragment_texture.xy + srctexsize.zw*_c3.w;

    float3 blur =
    (texture_sampler.Sample(texture_sampler_state, uv2 + float2(d1 * srctexsize.z, 0)).xyz +
    texture_sampler.Sample(texture_sampler_state, uv2 + float2(-d1 * srctexsize.z, 0)).xyz) *
    w1 +
    (texture_sampler.Sample(texture_sampler_state, uv2 + float2(d2 * srctexsize.z, 0)).xyz +
    texture_sampler.Sample(texture_sampler_state, uv2 + float2(-d2 * srctexsize.z, 0)).xyz) *
    w2 +
    (texture_sampler.Sample(texture_sampler_state, uv2 + float2(d3 * srctexsize.z, 0)).xyz +
    texture_sampler.Sample(texture_sampler_state, uv2 + float2(-d3 * srctexsize.z, 0)).xyz) *
    w3 +
    (texture_sampler.Sample(texture_sampler_state, uv2 + float2(d4 * srctexsize.z, 0)).xyz +
    texture_sampler.Sample(texture_sampler_state, uv2 + float2(-d4 * srctexsize.z, 0)).xyz) *
    w4;

    blur.xyz *= w_div;

    blur.xyz = blur.xyz*fscale + fbias;

    return float4(blur, 1.0);
}
