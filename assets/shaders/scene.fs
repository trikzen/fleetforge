// Lights one pixel: sun with shadows, sky light, robot headlights, and the glow map.
in vec3 vWorld;
in vec3 vNormal;
in vec3 vLocal;
in vec4 vColour;
in vec4 vSurface;
out vec4 fragColour;

uniform vec3 uEye;
uniform vec3 uSunDirection;
uniform vec3 uSun;
uniform vec3 uSky;
uniform vec3 uGround;
uniform vec3 uFog;
uniform float uFogDensity;

uniform mat4 uShadowMatrix;
uniform sampler2D uShadowMap;
uniform int uShadowSamples;
uniform float uShadowTexel;

// Coloured light lying on the floor, seen from above: orders, chargers, robots, dock lamps.
uniform sampler2D uGlowMap;
uniform vec2 uGlowSize;     // the area it covers, in cells
uniform float uGlowPower;

const int kMaxLamps = 16;
uniform int uLamps;
uniform vec4 uLampPosition[kMaxLamps];   // xyz, reach
uniform vec4 uLampDirection[kMaxLamps];  // xyz, cosine of the edge of the beam
uniform vec3 uLampColour;

float hash(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}
// Noise that repeats, from a picture made at the start: see Renderer3D::loadNoise.
uniform sampler2D uNoise;
uniform sampler2D uWords;
uniform vec3 uWordsColour;
float noise(vec2 p) { return texture(uNoise, p / 64.0).g; }
float clouds(vec2 p) { return texture(uNoise, p / 16.0).r; }
// 1 on a line at every whole number, 0 between. Softened by a pixel, so it doesn't shimmer.
float lineAt(float x, float width) {
    float d = abs(fract(x - 0.5) - 0.5);
    float soft = fwidth(x) * 1.3 + 0.00001;
    return (1.0 - smoothstep(width, width + soft, d)) * clamp(width * 6.0 / soft, 0.0, 1.0);
}

float sunlight(vec3 normal) {
    vec4 q = uShadowMatrix * vec4(vWorld + normal * 0.03, 1.0);
    vec3 p = q.xyz / q.w * 0.5 + 0.5;
    if (p.x < 0.0 || p.x > 1.0 || p.y < 0.0 || p.y > 1.0 || p.z > 1.0) {
        return 1.0;
    }
    // Several samples in a spiral, turned differently per pixel, give a soft edge.
    float turn = hash(gl_FragCoord.xy) * 6.283;
    float lit = 0.0;
    for (int i = 0; i < uShadowSamples; i++) {
        // From the outside in. When the first four agree, this is not an edge, and that's enough.
        if (i == 4 && (lit == 0.0 || lit == 4.0)) {
            return lit / 4.0;
        }
        float r = sqrt((float(uShadowSamples - i) - 0.5) / float(uShadowSamples)) * uShadowTexel;
        float a = float(i) * 2.39996 + turn;
        lit += p.z - 0.0008 > texture(uShadowMap, p.xy + vec2(cos(a), sin(a)) * r).r ? 0.0 : 1.0;
    }
    return lit / float(uShadowSamples);
}

float shine(vec3 normal, vec3 halfway, float roughness) {
    float a2 = pow(roughness, 4.0);
    float d = max(dot(normal, halfway), 0.0);
    float k = d * d * (a2 - 1.0) + 1.0;
    return min(a2 / (3.14159 * k * k), 6.0);
}

void main() {
    vec3 colour = pow(vColour.rgb, vec3(2.2));
    if (vColour.a > 0.0) {  // it glows by itself; the sides a bit less, so it keeps its shape
        float side = 0.62 + 0.38 * normalize(vNormal).y * step(0.0, vNormal.y)
                   - 0.12 * abs(vNormal.x);
        fragColour = vec4(colour * vColour.a * side, 1.0);
        return;
    }
    vec3 normal = normalize(vNormal);
    vec3 toEye = normalize(uEye - vWorld);
    int material = int(vSurface.x + 0.5);
    float roughness = vSurface.y;
    if (material >= 4) {  // paint on the floor: no light or dark line along its thin sides
        normal = vec3(0.0, 1.0, 0.0);
    }

    if (material == 1) {  // concrete: stains, and a joint every 5 cells
        float big = clouds(vWorld.xz * 0.55);
        colour *= 0.82 + 0.3 * big + 0.1 * (noise(vWorld.xz * 14.0) - 0.5);
        colour *= 1.0 - 0.16 * smoothstep(0.5, 0.7, clouds(vWorld.xz * 0.23 + 9.0));
        colour *= 1.0 - 0.5 * max(lineAt(vWorld.x / 5.0, 0.0035), lineAt(vWorld.z / 5.0, 0.0035));
        roughness = 0.35 + 0.3 * big;
    } else if (material == 2) {  // cardboard with a strip of tape
        colour *= 0.94 + 0.12 * noise(vWorld.xz * 11.0 + vWorld.y * 13.0);
        float across = abs(vNormal.x) > 0.7 ? vLocal.z : vLocal.x;
        colour = mix(colour, vec3(0.72, 0.58, 0.38), abs(across) < 0.035 ? 0.7 : 0.0);
    } else if (material == 3) {  // metal wall panels
        float along = abs(normal.x) > 0.5 ? vWorld.z : vWorld.x;
        colour *= 1.0 - 0.2 * lineAt(along / 1.5, 0.012);
    } else if (material == 5) {  // no access: stripes like hazard tape, half a cell wide
        float along = vLocal.x - vLocal.z;  // the pattern repeats every cell, so it runs on
        float fromMiddle = abs(fract(along + 0.25) - 0.5);
        float soft = min(fwidth(along) * 0.7, 0.25);
        colour = mix(colour, vec3(0.042, 0.034, 0.027),
                     smoothstep(0.25 - soft, 0.25 + soft, fromMiddle));
    } else if (material == 6) {  // words painted on the floor
        colour = mix(colour, pow(uWordsColour, vec3(2.2)),
                     texture(uWords, vLocal.xz / vSurface.zw + 0.5).a);
    }

    vec3 sunDirection = uSunDirection;
    float facing = max(dot(normal, sunDirection), 0.0);
    float sun = facing > 0.0 ? facing * sunlight(normal) : 0.0;
    float fresnel = 0.04 + 0.96 * pow(1.0 - max(dot(normal, toEye), 0.0), 5.0);

    vec3 light = uSun * sun + mix(uGround, uSky, normal.y * 0.5 + 0.5);
    vec3 result = colour * light;
    result += uSun * sun * shine(normal, normalize(sunDirection + toEye), roughness) * 0.045;
    result += uSky * fresnel * (1.0 - roughness) * 0.5;

    // Sides of things pick up the glow just in front of them, and it fades with height.
    vec2 glowAt = (vWorld.xz + normal.xz * 0.55) / uGlowSize + 0.5;
    vec3 glow = texture(uGlowMap, glowAt).rgb;
    result += colour * glow * glow * uGlowPower * exp(-max(vWorld.y, 0.0) * 0.55);

    // The walls stop the headlights, also when they are lowered to look inside.
    bool inside = all(lessThan(abs(vWorld.xz), uGlowSize * 0.5 - 2.0));
    for (int i = 0; i < uLamps && inside; i++) {
        vec3 toLamp = uLampPosition[i].xyz - vWorld;
        float distance = length(toLamp);
        if (distance > uLampPosition[i].w) {
            continue;
        }
        toLamp /= distance;
        float edge = uLampDirection[i].w;
        float beam = smoothstep(edge, mix(edge, 1.0, 0.6), dot(-toLamp, uLampDirection[i].xyz));
        float reach = 1.0 - pow(distance / uLampPosition[i].w, 4.0);
        float power = beam * reach * reach / (1.0 + distance * distance);
        float towards = max(dot(normal, toLamp), 0.0);
        float gloss = shine(normal, normalize(toLamp + toEye), roughness);
        result += uLampColour * power * towards * (colour + min(gloss, 5.0) * 0.05);
    }

    float haze = 1.0 - exp(-max(length(uEye - vWorld) - 20.0, 0.0) * uFogDensity);
    fragColour = vec4(mix(result, uFog, haze), 1.0);
}
