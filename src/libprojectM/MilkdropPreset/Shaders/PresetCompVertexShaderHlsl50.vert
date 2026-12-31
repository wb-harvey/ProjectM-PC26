void main(float2 vertex_position : ATTRIBUTE0,
          float4 vertex_color : ATTRIBUTE1,
          float2 vertex_texture : ATTRIBUTE2,
          float2 vertex_rad_ang : ATTRIBUTE3,
          out float4 frag_COLOR : COLOR,
          out float2 frag_TEXCOORD0 : TEXCOORD0,
          out float2 frag_TEXCOORD1 : TEXCOORD1,
          out float4 position : SV_Position)
{
    position = ClipPosition(float4(vertex_position, 0.0, 1.0));
    frag_COLOR = vertex_color;
    frag_TEXCOORD0 = vertex_texture;
    frag_TEXCOORD1 = vertex_rad_ang;
}
