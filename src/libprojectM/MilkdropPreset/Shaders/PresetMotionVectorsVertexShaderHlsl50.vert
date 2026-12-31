
float4x4 vertex_transformation;
float length_multiplier;
float minimum_length;

Texture2D warp_coordinates;
SamplerState warp_coordinates_state;

void main(float2 vertex_position : ATTRIBUTE0,
          float4 vertex_color : ATTRIBUTE1,
          uint vertex_id : SV_VertexID,
          out float4 fragment_color : COLOR,
          out float4 position : SV_Position)
{
    // Input positions are given in texture coordinates (0...1), not the usual
    // screen coordinates.
    float2 pos = vertex_position;

    if (vertex_id % 2 == 1)
    {
        // Reverse propagation using the u/v texture written in the previous frame.
        // Milkdrop's original code did a simple bilinear interpolation, but here it was already
        // done by the fragment shader during the warp mesh drawing. We just need to look up the
        // motion vector coordinate.
        // We simply invert the y coordinate because it's easier than flipping the u/v texture.
        float2 oldUV = warp_coordinates.SampleLevel(warp_coordinates_state, float2(pos.x, 1.0 - pos.y), 0).xy;

        // Enforce minimum trail length
        float2 dist = oldUV - pos;
        dist *= length_multiplier;
        float len = length(dist);
        if (len > minimum_length)
        {}
        else if (len > 0.00000001f)
        {
            len = minimum_length / len;
            dist *= len;
        }
        else
        {
            dist = float2(minimum_length, minimum_length);
        }

        pos += dist;
    }

    // Transform positions from 0...1 to -1...1 in each direction.
    pos = pos * 2.0 - 1.0;

    // Flip final Y, as we draw this top-down, which is bottom-up in the image.
    pos.y = -pos.y;

    // Now we've got the usual coordinates, apply our orthogonal transformation.
    position = ClipPosition(mul(vertex_transformation, float4(pos, 0.0, 1.0)));
    fragment_color = vertex_color;
}
