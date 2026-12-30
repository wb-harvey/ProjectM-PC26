float4x4 vertex_transformation;

void main(float2 vertex_position : ATTRIBUTE0,
          float4 vertex_color : ATTRIBUTE1,
          float2 vertex_texture : ATTRIBUTE2,
          out float4 fragment_color : COLOR,
          out float2 fragment_texture : TEXCOORD,
          out float4 position : SV_Position)
{
    position = ClipPosition(mul(vertex_transformation, float4(vertex_position, 0.0, 1.0)));
    fragment_color = vertex_color;
    fragment_texture = vertex_texture;
}
