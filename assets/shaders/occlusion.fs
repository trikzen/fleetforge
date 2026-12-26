// Ambient occlusion: corners and gaps get less light. For each pixel, try points just above the
// surface and count how many are hidden behind something.
in vec2 vUv;
out vec4 fragColour;
uniform sampler2D uDepth;
uniform mat4 uViewProjection;
uniform mat4 uInverse;
uniform vec2 uPixel;
uniform int uSamples;
uniform float uSlack;  // depth is not exact: a surface must not hide itself

const float kRadius = 0.6;

vec3 worldAt(vec2 uv) {
    vec4 p = uInverse * vec4(vec3(uv, texture(uDepth, uv).r) * 2.0 - 1.0, 1.0);
    return p.xyz / p.w;
}
float hash(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}
void main() {
    if (texture(uDepth, vUv).r >= 0.99999) {
        fragColour = vec4(1.0);
        return;
    }
    // The surface direction, from the neighbours that are closest in depth.
    vec3 p = worldAt(vUv);
    vec3 right = worldAt(vUv + vec2(uPixel.x, 0.0)) - p;
    vec3 left = p - worldAt(vUv - vec2(uPixel.x, 0.0));
    vec3 up = worldAt(vUv + vec2(0.0, uPixel.y)) - p;
    vec3 down = p - worldAt(vUv - vec2(0.0, uPixel.y));
    vec3 normal = normalize(cross(dot(right, right) < dot(left, left) ? right : left,
                                  dot(up, up) < dot(down, down) ? up : down));
    vec3 side = normalize(cross(normal, abs(normal.y) < 0.9 ? vec3(0, 1, 0) : vec3(1, 0, 0)));
    vec3 other = cross(normal, side);
    float turn = hash(gl_FragCoord.xy) * 6.283;
    float hidden = 0.0;
    for (int i = 0; i < uSamples; i++) {
        float f = (float(i) + 0.5) / float(uSamples);
        float a = float(i) * 2.39996 + turn;
        vec3 direction = (side * cos(a) + other * sin(a)) * sqrt(f) + normal * sqrt(1.0 - f);
        vec3 probe = p + normal * 0.015 + direction * kRadius * mix(0.08, 1.0, fract(float(i) * 0.618));
        vec4 q = uViewProjection * vec4(probe, 1.0);
        vec3 screen = q.xyz / q.w * 0.5 + 0.5;
        if (texture(uDepth, screen.xy).r < screen.z - uSlack) {
            float distance = length(worldAt(screen.xy) - p);
            hidden += smoothstep(kRadius * 2.2, kRadius * 0.7, distance);
        }
    }
    fragColour = vec4(vec3(1.0 - hidden / float(uSamples)), 1.0);
}
