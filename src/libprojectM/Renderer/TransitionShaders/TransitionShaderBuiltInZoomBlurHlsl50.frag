static const float maximumStrength = 0.3;
static const float PI = 3.141592653589793;

float Exponential_easeInOut(float begin, float change, float duration, float time)
{
    if (time == 0.0)
    {
        return begin;
    }
    if (time == duration)
    {
        return begin + change;
    }
    time = time / (duration / 2.0);
    if (time < 1.0)
    {
        return change / 2.0 * exp2(10.0 * (time - 1.0)) + begin;
    }
    return change / 2.0 * (-exp2(-10.0 * (time - 1.0)) + 2.0) + begin;
}

float Sinusoidal_easeInOut(float begin, float change, float duration, float time)
{
    return -change / 2.0 * (cos(PI * time / duration) - 1.0) + begin;
}

float random(float3 position, float3 scale)
{
    return frac(sin(dot(position, scale)) * 43758.5453);
}

float3 crossFade(float2 uv, float dissolve)
{
    return lerp(ReadOld(uv).rgb, ReadNew(uv).rgb, dissolve);
}

void mainImage(out float4 fragColor, float2 fragCoord)
{
    float2 texCoord = fragCoord / iResolution.xy;
    float progress = iProgressCosine;
    float2 center = float2(0.5, 0.5);
    float dissolve = Exponential_easeInOut(0.0, 1.0, 1.0, progress);

    // Mirrored sinusoidal loop. 0->strength then strength->0
    float strength = Sinusoidal_easeInOut(0.0, maximumStrength, 0.5, progress);

    float3 color = 0.0;
    float total = 0.0;
    float2 toCenter = center - texCoord;

    // randomize the lookup values to hide the fixed number of samples
    float offset = random(float3(fragCoord, 0.5), float3(12.9898, 78.233, 151.7182)) * 0.5;

    for (int t = 0; t <= 20; t++)
    {
        float percent = (float(t) + offset) / 20.0;
        float weight = percent - percent * percent;
        color += crossFade(texCoord + toCenter * percent * strength, dissolve) * weight;
        total += weight;
    }

    fragColor = float4(color / total, 1.0);
}
