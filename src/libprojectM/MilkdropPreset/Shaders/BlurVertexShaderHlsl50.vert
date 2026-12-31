int flipVertical;

void main(float2 vertex_position : ATTRIBUTE0,
          float2 vertex_texture : ATTRIBUTE2,
          out float2 fragment_texture : TEXCOORD,
          out float4 position : SV_Position)
{
    position = ClipPosition(float4(vertex_position, 0.0, 1.0));
    fragment_texture = vertex_texture;

    // Vertically flip main texture, but not the already blurred ones.
    if (flipVertical == 1)
    {
        fragment_texture.y = 1.0 - fragment_texture.y;
    }
}
