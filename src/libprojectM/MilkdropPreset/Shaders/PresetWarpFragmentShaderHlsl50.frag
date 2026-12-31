Texture2D texture_sampler;
SamplerState texture_sampler_state;

void main(float4 frag_COLOR : COLOR,
          float4 frag_TEXCOORD0 : TEXCOORD0,
          float2 frag_TEXCOORD1 : TEXCOORD1,
          out float4 color : SV_Target0,
          out float2 texCoords : SV_Target1)
{
    // Main image
    color = frag_COLOR * texture_sampler.Sample(texture_sampler_state, frag_TEXCOORD0.xy);
    // Motion vector grid u/v coords for the next frame
    texCoords = frag_TEXCOORD0.xy;
}
