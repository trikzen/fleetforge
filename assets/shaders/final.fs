// Puts the parts together: scene, darker corners, glow, backdrop, film-like brightness.
in vec2 vUv;
out vec4 fragColour;
uniform sampler2D uScene;
uniform sampler2D uDepth;
uniform sampler2D uOcclusion;
uniform sampler2D uGlowNear;
uniform sampler2D uGlowWide;
uniform float uOcclusionPower;
uniform float uGlow;
uniform float uExposure;
uniform float uVignette;
uniform vec3 uBackdropTop;
uniform vec3 uBackdropBottom;
void main() {
    vec3 colour;
    if (texture(uDepth, vUv).r >= 0.99999) {
        colour = pow(mix(uBackdropBottom, uBackdropTop, smoothstep(0.0, 1.0, vUv.y)), vec3(2.2));
    } else {
        colour = texture(uScene, vUv).rgb;
        colour *= mix(1.0, texture(uOcclusion, vUv).r, uOcclusionPower);
    }
    colour += (texture(uGlowNear, vUv).rgb * 0.6 + texture(uGlowWide, vUv).rgb * 0.8) * uGlow;
    colour *= uExposure;
    colour = clamp((colour * (2.51 * colour + 0.03)) / (colour * (2.43 * colour + 0.59) + 0.14), 0.0, 1.0);
    vec2 middle = vUv - 0.5;
    colour *= 1.0 - uVignette * dot(middle, middle) * 1.6;
    colour = pow(colour, vec3(1.0 / 2.2));
    fragColour = vec4(colour, dot(colour, vec3(0.299, 0.587, 0.114)));  // brightness for smooth.fs
}
