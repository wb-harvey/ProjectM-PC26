precision mediump float;

in vec4 fragment_color;
in vec2 fragment_texture;

uniform sampler2D texture_sampler;
uniform int blend_mode; // See Sprite::BlendMode
uniform float opacity;

out vec4 color;

void main(){
    vec4 texel = texture(texture_sampler, fragment_texture.st);

    if (blend_mode == 1 || blend_mode == 2)
    {
        // Decal and additive: opacity is brightness
        color = vec4(texel.rgb * opacity, 1.0);
    }
    else if (blend_mode == 3 || blend_mode == 5 || blend_mode == 6)
    {
        // Source color, multiplicative and subtractive: no opacity
        color = vec4(texel.rgb, 1.0);
    }
    else if (blend_mode == 4)
    {
        // Color key
        color = vec4(texel.rgb, texel.a * opacity);
    }
    else if (blend_mode == 7)
    {
        // Invert
        color = vec4(1.0 - texel.rgb, texel.a * opacity);
    }
    else if (blend_mode == 8)
    {
        // Cut-off: the tint of a preset's sprite is always white, which is reversed to black
        color = vec4(0.0, 0.0, 0.0, texel.a * opacity);
    }
    else if (blend_mode == 9)
    {
        // Darken
        color = vec4(clamp(texel.rgb + 0.5, 0.0, 1.0), 1.0);
    }
    else if (blend_mode == 10)
    {
        // Vivid
        color = vec4(clamp(texel.rgb * 2.0, 0.0, 1.0), 1.0);
    }
    else
    {
        // Blend: the transparency of the image isn't used
        color = vec4(texel.rgb, opacity);
    }
}
