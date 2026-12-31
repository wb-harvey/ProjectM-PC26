Texture2D texture_sampler;
SamplerState texture_sampler_state;
int blend_mode; // See Sprite::BlendMode
float opacity;

float4 main(float4 fragment_color : COLOR, float2 fragment_texture : TEXCOORD) : SV_Target
{
    float4 texel = texture_sampler.Sample(texture_sampler_state, fragment_texture);

    if (blend_mode == 1 || blend_mode == 2)
    {
        // Decal and additive: opacity is brightness
        return float4(texel.rgb * opacity, 1.0);
    }
    if (blend_mode == 3 || blend_mode == 5 || blend_mode == 6)
    {
        // Source color, multiplicative and subtractive: no opacity
        return float4(texel.rgb, 1.0);
    }
    if (blend_mode == 4)
    {
        // Color key
        return float4(texel.rgb, texel.a * opacity);
    }
    if (blend_mode == 7)
    {
        // Invert
        return float4(1.0 - texel.rgb, texel.a * opacity);
    }
    if (blend_mode == 8)
    {
        // Cut-off: the tint of a preset's sprite is always white, which is reversed to black
        return float4(0.0, 0.0, 0.0, texel.a * opacity);
    }
    if (blend_mode == 9)
    {
        // Darken
        return float4(saturate(texel.rgb + 0.5), 1.0);
    }
    if (blend_mode == 10)
    {
        // Vivid
        return float4(saturate(texel.rgb * 2.0), 1.0);
    }

    // Blend: the transparency of the image isn't used
    return float4(texel.rgb, opacity);
}
