// Blurs in one direction. Run it twice, across and down.
in vec2 vUv;
out vec4 fragColour;
uniform sampler2D uPicture;
uniform vec2 uStep;
uniform int uRadius;
uniform float uThreshold;  // only keep light brighter than this (for the glow)
void main() {
    vec3 sum = vec3(0.0);
    float total = 0.0;
    float spread = float(uRadius) * 0.45;
    for (int i = -uRadius; i <= uRadius; i++) {
        float weight = exp(-float(i * i) / (2.0 * spread * spread));
        vec3 c = texture(uPicture, vUv + uStep * float(i)).rgb;
        sum += min(max(c - uThreshold, 0.0), vec3(6.0)) * weight;
        total += weight;
    }
    fragColour = vec4(sum / total, 1.0);
}
