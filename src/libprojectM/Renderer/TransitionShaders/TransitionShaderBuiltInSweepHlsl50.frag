// Side-to-side sweep with random angle and transition zone width
void mainImage(out float4 fragColor, float2 fragCoord)
{
    float2 uv = fragCoord / iResolution.xy;
    float3 imgOld = ReadOld(uv).xyz;
    float3 imgNew = ReadNew(uv).xyz;

    // Blending
    float currentAngle = Modulo(float(iRandStatic.x), 360.0);
    float blendWidth = Modulo(float(iRandStatic.y) * 0.001, 0.3) + 0.1;

    uv -= 0.5;
    // The angle has no meaning in the exact center.
    float angle = radians(90.0) - radians(currentAngle) + (any(uv != 0.0) ? atan2(uv.y, uv.x) : 0.0);

    float len = length(uv) / sqrt(2.0);
    uv = float2(cos(angle) * len, sin(angle) * len) + 0.5;

    float3 col = lerp(imgNew, imgOld, smoothstep(iProgressCosine, iProgressCosine + blendWidth, (uv.x / (1.0 + 2.0 * blendWidth)) + blendWidth));

    // Output to screen
    fragColor = float4(col, 1.0);
}
