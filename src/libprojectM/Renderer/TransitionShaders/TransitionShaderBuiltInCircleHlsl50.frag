// Circular blend with soft edge, inside-out or outside-in
// Source: https://www.shadertoy.com/view/NdGfzG
void mainImage(out float4 fragColor, float2 fragCoord)
{
    float2 uv = fragCoord / iResolution.xy;
    float aspect = iResolution.y / iResolution.x;

    // Randomize direction and edge width
    float inOrOut = Modulo(float(iRandStatic.x) * 0.01, 2.0);

    float progress;
    float3 imgInner, imgOuter;
    if (inOrOut < 1.0)
    {
        imgInner = ReadOld(uv).xyz;
        imgOuter = ReadNew(uv).xyz;
        progress = iProgressCosine;
    }
    else
    {
        imgOuter = ReadOld(uv).xyz;
        imgInner = ReadNew(uv).xyz;
        progress = 1.0 - iProgressCosine;
    }
    float blendWidth = Modulo(float(iRandStatic.y) * 0.001, 0.1) + 0.05;
    progress = progress * (1.0 + blendWidth) - blendWidth;

    // Blending
    float2 center = float2(0.5, 0.5);
    float rad = length(float2(center.x / aspect, center.y)) * progress;
    float rad2 = rad + blendWidth;
    float r1 = length(float2((uv.x - center.x) / aspect, uv.y - center.y));

    float3 col;
    if (r1 > rad2)
    {
        col = imgInner;
    }
    else if (r1 > rad)
    {
        col = lerp(imgOuter, imgInner, (r1 - rad) / (rad2 - rad));
    }
    else
    {
        col = imgOuter;
    }

    // Output to screen
    fragColor = float4(col, 1.0);
}
