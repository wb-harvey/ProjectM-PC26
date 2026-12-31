float4 main(float4 position : SV_Position) : SV_Target
{
    float4 color = 1.0;
    mainImage(color, position.xy);
    return float4(color.rgb, 1.0);
}
