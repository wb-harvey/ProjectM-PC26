precision mediump float;

in vec4 fragment_color;
in vec2 fragment_texture;

uniform sampler2D texture_sampler;
uniform float texture_alpha; // 1 to also use the alpha channel of the texture

out vec4 color;

void main(){
    // Milkdrop only uses the vertex alpha. The alpha channel of the main texture contains leftovers from
    // blending, and using it would make the image fade out over time.
    vec4 texel = texture(texture_sampler, fragment_texture.st);
    color = fragment_color * vec4(texel.rgb, mix(1.0, texel.a, texture_alpha));
}
