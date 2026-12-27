// Smooths jagged edges (FXAA): finds the direction of an edge and blurs along it.
in vec2 vUv;
out vec4 fragColour;
uniform sampler2D uPicture;
uniform vec2 uPixel;
void main() {
    vec4 middle = texture(uPicture, vUv);
    float nw = texture(uPicture, vUv + vec2(-1.0, 1.0) * uPixel).a;
    float ne = texture(uPicture, vUv + vec2(1.0, 1.0) * uPixel).a;
    float sw = texture(uPicture, vUv + vec2(-1.0, -1.0) * uPixel).a;
    float se = texture(uPicture, vUv + vec2(1.0, -1.0) * uPixel).a;
    float low = min(middle.a, min(min(nw, ne), min(sw, se)));
    float high = max(middle.a, max(max(nw, ne), max(sw, se)));
    if (high - low < max(0.04, high * 0.12)) {
        fragColour = vec4(middle.rgb, 1.0);
        return;
    }
    // Brightness changes across the edge, so the edge itself runs at right angles to the change.
    vec2 change = vec2((ne + se) - (nw + sw), (nw + ne) - (sw + se));
    vec2 along = vec2(-change.y, change.x);
    float reduce = max((nw + ne + sw + se) * 0.03125, 0.0078125);
    float scale = 1.0 / (min(abs(along.x), abs(along.y)) + reduce);
    vec2 stepBy = clamp(along * scale, -8.0, 8.0) * uPixel;
    vec3 near = 0.5 * (texture(uPicture, vUv - stepBy / 6.0).rgb + texture(uPicture, vUv + stepBy / 6.0).rgb);
    vec4 far1 = texture(uPicture, vUv - stepBy * 0.5);
    vec4 far2 = texture(uPicture, vUv + stepBy * 0.5);
    vec3 wide = near * 0.5 + 0.25 * (far1.rgb + far2.rgb);
    float brightness = dot(wide, vec3(0.299, 0.587, 0.114));
    fragColour = vec4(brightness < low || brightness > high ? near : wide, 1.0);
}
