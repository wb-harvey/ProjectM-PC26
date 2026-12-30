Texture2D texture_sampler;
SamplerState texture_sampler_state;
float texture_alpha; // 1 to also use the alpha channel of the texture

float4 main(float4 fragment_color : COLOR, float2 fragment_texture : TEXCOORD) : SV_Target
{
    // Milkdrop only uses the vertex alpha. The alpha channel of the main texture contains leftovers from
    // blending, and using it would make the image fade out over time.
    float4 texel = texture_sampler.Sample(texture_sampler_state, fragment_texture);
    return fragment_color * float4(texel.rgb, lerp(1.0, texel.a, texture_alpha));
}
