void main(float2 iPosition : ATTRIBUTE0,
          out float4 position : SV_Position)
{
    position = ClipPosition(float4(iPosition, 0.0, 1.0));
}
