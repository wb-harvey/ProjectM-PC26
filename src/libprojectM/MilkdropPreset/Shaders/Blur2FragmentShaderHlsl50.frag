Texture2D texture_sampler;
SamplerState texture_sampler_state;
float4 _c0; // source texsize (.xy), and inverse (.zw)
float4 _c5; // w1,w2,d1,d2
float4 _c6; // w_div, edge_darken_c1, edge_darken_c2, edge_darken_c3

float4 main(float2 fragment_texture : TEXCOORD) : SV_Target
{
    // SHORT VERTICAL PASS 2:
    #define srctexsize _c0
    #define w1 _c5.x
    #define w2 _c5.y
    #define d1 _c5.z
    #define d2 _c5.w
    #define edge_darken_c1 _c6.y
    #define edge_darken_c2 _c6.z
    #define edge_darken_c3 _c6.w
    #define w_div   _c6.x

    // note: if you just take one sample at exactly uv.xy, you get an avg of 4
    // pixels.

    // No offset needed, see the first pass.
    float2 uv2 = fragment_texture.xy;

    float3 blur =
    (texture_sampler.Sample(texture_sampler_state, uv2 + float2(0, d1 * srctexsize.w)).xyz +
    texture_sampler.Sample(texture_sampler_state, uv2 + float2(0, -d1 * srctexsize.w)).xyz) *
    w1 +
    (texture_sampler.Sample(texture_sampler_state, uv2 + float2(0, d2 * srctexsize.w)).xyz +
    texture_sampler.Sample(texture_sampler_state, uv2 + float2(0, -d2 * srctexsize.w)).xyz) *
    w2;
    blur.xyz *= w_div;

    // tone it down at the edges (only happens on 1st X pass!)
    // Milkdrop has no half-pixel offset here, so the first row and column are exactly at 0.
    float2 edge = fragment_texture.xy - 0.5 * float2(abs(ddx(fragment_texture.x)), abs(ddy(fragment_texture.y)));
    float t = max(0.0, min(min(edge.x, edge.y), 1.0 - max(edge.x, edge.y)));
    t = sqrt(t);
    t = edge_darken_c1 + edge_darken_c2 * clamp(t * edge_darken_c3, 0.0, 1.0);
    blur.xyz *= t;

    return float4(blur, 1.0);
}
