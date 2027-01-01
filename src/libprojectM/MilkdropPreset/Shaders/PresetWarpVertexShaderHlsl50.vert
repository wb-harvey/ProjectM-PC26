#define pos vertex_position
#define radius rad_ang.x
#define angle rad_ang.y
#define zoom transforms.x
#define zoomExp transforms.y
#define rot transforms.z
#define warp transforms.w

#define aspectX aspect.x
#define aspectY aspect.y
#define invAspectX aspect.z
#define invAspectY aspect.w

float4x4 vertex_transformation;
float4 aspect;
float warpTime;
float warpScaleInverse;
float4 warpFactors;
float2 texelOffset;
float decay;
float2 halfPixel; // Half the size of a pixel in texture coordinates
int useBlendVertices;

// pow() only accepts positive values, but presets can use a negative zoom. Milkdrop calculated this without a shader.
float Power(float base, float exponent)
{
    float result = pow(abs(base), exponent);
    return base < 0.0 && frac(abs(exponent) * 0.5) == 0.5 ? -result : result;
}

void main(float2 vertex_position : ATTRIBUTE0,
          float2 rad_ang : ATTRIBUTE3,
          float4 transforms : ATTRIBUTE4,
          float2 warp_center : ATTRIBUTE5,
          float2 warp_distance : ATTRIBUTE6,
          float2 stretch : ATTRIBUTE7,
          float3 blend_vertex : ATTRIBUTE8, // Final u, v and alpha, only used in double presets
          out float4 frag_COLOR : COLOR,
          out float4 frag_TEXCOORD0 : TEXCOORD0,
          out float2 frag_TEXCOORD1 : TEXCOORD1,
          out float4 position : SV_Position)
{
    position = ClipPosition(mul(vertex_transformation, float4(pos, 0.0, 1.0)));

    float zoom2 = Power(zoom, Power(zoomExp, radius * 2.0 - 1.0));
    float zoom2Inverse = 1.0 / zoom2;

    // Initial texture coordinates, with built-in zoom factor
    // Direct3D 9 has its pixel centers on whole coordinates, so in Milkdrop the pixel in the middle of the image
    // is exactly on the zoom/rotation center. Half a pixel is removed here and added again at the end to match this.
    float u = (pos.x * 0.5 - halfPixel.x) * aspectX * zoom2Inverse + 0.5;
    float v = (pos.y * 0.5 - halfPixel.y) * aspectY * zoom2Inverse + 0.5;

    // original UV coordinates
    float2 uv_original = float2(pos.x * 0.5 + 0.5 + texelOffset.x,
                            pos.y * 0.5 + 0.5 + texelOffset.y);

    // Stretch on X, Y
    u = (u - warp_center.x) / stretch.x + warp_center.x;
    v = (v - warp_center.y) / stretch.y + warp_center.y;

    // Warping
    // The positions point down here, but up in MilkDrop, so y is negated. Otherwise the motion is upside down.
    float2 warpPos = float2(pos.x, -pos.y);
    u += warp * 0.0035 * sin(warpTime * 0.333 + warpScaleInverse * (warpPos.x * warpFactors.x - warpPos.y * warpFactors.w));
    v += warp * 0.0035 * cos(warpTime * 0.375 - warpScaleInverse * (warpPos.x * warpFactors.z + warpPos.y * warpFactors.y));
    u += warp * 0.0035 * cos(warpTime * 0.753 - warpScaleInverse * (warpPos.x * warpFactors.y - warpPos.y * warpFactors.z));
    v += warp * 0.0035 * sin(warpTime * 0.825 + warpScaleInverse * (warpPos.x * warpFactors.x + warpPos.y * warpFactors.w));

    // Rotation
    float u2 = u - warp_center.x;
    float v2 = v - warp_center.y;

    float cosRotation = cos(rot);
    float sinRotation = sin(rot);
    u = u2 * cosRotation - v2 * sinRotation + warp_center.x;
    v = u2 * sinRotation + v2 * cosRotation + warp_center.y;

    // Translation
    u -= warp_distance.x;
    v -= warp_distance.y;

    // Undo aspect ratio fix
    u = (u - 0.5) * invAspectX + 0.5;
    v = (v - 0.5) * invAspectY + 0.5;

    // Final half-texel offset
    u += halfPixel.x + texelOffset.x;
    v += halfPixel.y + texelOffset.y;

    // Without motion, both positions have to be exactly the same. Presets use the direction of the motion, which would
    // otherwise come from the rounding error.
    if (abs(u - uv_original.x) < 0.000001 && abs(v - uv_original.y) < 0.000001)
    {
        u = uv_original.x;
        v = uv_original.y;
    }

    float alpha = 1.0;
    if (useBlendVertices != 0)
    {
        u = blend_vertex.x;
        v = blend_vertex.y;
        alpha = blend_vertex.z;
    }

    frag_COLOR = float4(decay, decay, decay, alpha);
    frag_TEXCOORD0 = float4(u, v, uv_original);
    frag_TEXCOORD1 = rad_ang;
}
