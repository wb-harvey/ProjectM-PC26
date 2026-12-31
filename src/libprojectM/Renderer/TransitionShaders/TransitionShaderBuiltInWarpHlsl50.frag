// Horizontal/vertical warp effect
// Source: https://www.shadertoy.com/view/ssj3Dh
void mainImage(out float4 fragColor, float2 fragCoord)
{
    float2 uv = fragCoord / iResolution.xy;

    // Randomize direction
    float direction = Modulo(float(iRandStatic.x) * 0.01, 4.0);
    float coord;
    if (direction < 1.0) coord = uv.x;
    else if (direction < 2.0) coord = 1.0 - uv.x;
    else if (direction < 3.0) coord = uv.y;
    else coord = 1.0 - uv.y;

    // Blending
    float x = smoothstep(0.0, 1.0, iProgressCosine * 2.0 + coord - 1.0);
    fragColor = lerp(ReadOld((uv - 0.5) * (1.0 - x) + 0.5), ReadNew((uv - 0.5) * x + 0.5), x);
}
