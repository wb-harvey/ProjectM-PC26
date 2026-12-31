// Simple crossfade effect from old to new
void mainImage(out float4 fragColor, float2 fragCoord)
{
    float2 uv = fragCoord / iResolution.xy;

    // Blending
    fragColor = lerp(ReadOld(uv), ReadNew(uv), iProgressCosine);
}
