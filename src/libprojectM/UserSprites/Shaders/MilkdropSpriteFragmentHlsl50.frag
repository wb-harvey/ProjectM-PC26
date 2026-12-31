Texture2D texture_sampler;
SamplerState texture_sampler_state;
int blend_mode;

float4 main(float4 fragment_color : COLOR, float2 fragment_texture : TEXCOORD) : SV_Target
{
    float4 texel = texture_sampler.Sample(texture_sampler_state, fragment_texture);

    // See the GLSL version for the settings used in Milkdrop.
    switch (blend_mode)
    {
        case 0:
            // Vertex and texture color are multiplied. Only uses the vertex alpha.
            return float4(fragment_color.rgb * texel.rgb, fragment_color.a);

        case 1:
        case 2:
            // Vertex and texture color are multiplied and then scaled by the vertex alpha.
            return float4(fragment_color.rgb * texel.rgb * fragment_color.a, 1.0);

        case 3:
            // Only uses the texture color.
            return float4(texel.rgb, 1.0);

        default:
            // Vertex and texture are multiplied, including the alpha values.
            return fragment_color * texel;
    }
}
