// Fractal, plasma-like transition effect with random scales and noise seeds.
// Source: https://www.shadertoy.com/view/MstBzf

float sinNoise(float2 uv)
{
    return frac(abs(sin(uv.x * 0.018 + uv.y * 0.3077) * (float(iRandStatic.x) * 0.001)));
}

float valueNoise(float2 uv, float scale)
{
    float2 luv = frac(uv * scale);
    float2 luvs = smoothstep(0.0, 1.0, luv);
    float2 id = floor(uv * scale);
    float tl = sinNoise(id + float2(0.0, 1.0));
    float tr = sinNoise(id + float2(1.0, 1.0));
    float t = lerp(tl, tr, luvs.x);

    float bl = sinNoise(id + float2(0.0, 0.0));
    float br = sinNoise(id + float2(1.0, 0.0));
    float b = lerp(bl, br, luvs.x);

    return lerp(b, t, luvs.y) * 2.0 - 1.0;
}

void mainImage(out float4 fragColor, float2 fragCoord)
{
    // Normalized pixel coordinates (from 0 to 1)
    float2 uv = fragCoord / iResolution.xy;

    float3 imgOld = ReadOld(uv).xyz;
    float3 imgNew = ReadNew(uv).xyz;

    uv.y /= iResolution.x / iResolution.y;

    float scale = Modulo(float(iRandStatic.y) * 0.01, 7.0) * 4.0 + 4.0;

    float fractValue = 0.0;
    float amp = 1.0;
    for (int i = 0; i < 16; i++)
    {
        fractValue += valueNoise(uv, float(i + 1) * scale) * amp;
        amp *= 0.5;
    }

    fractValue *= 0.25;
    fractValue += 0.5;

    float cutoff = smoothstep(iProgressCosine + 0.1, iProgressCosine - 0.1, fractValue);
    float3 col = lerp(imgOld, imgNew, cutoff);

    // Output to screen
    fragColor = float4(col, 1.0);
}
