// Places one instance: size it, round its edges, turn it, move it.
layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec4 aRow0;
layout(location = 3) in vec4 aRow1;
layout(location = 4) in vec4 aRow2;
layout(location = 5) in vec4 aSize;
layout(location = 6) in vec4 aColour;
layout(location = 7) in vec4 aSurface;

invariant gl_Position;  // the same to the last bit in every shader that uses this file

uniform mat4 uViewProjection;
uniform float uRounded;

out vec3 vWorld;
out vec3 vNormal;
out vec3 vLocal;
out vec4 vColour;
out vec4 vSurface;

void main() {
    float edge = aSize.w * uRounded;
    vec3 local = aPosition * (aSize.xyz - 2.0 * edge) + aNormal * edge;
    vec3 normal = uRounded > 0.5 ? aNormal : normalize(aNormal / aSize.xyz);
    vec4 point = vec4(local, 1.0);
    vWorld = vec3(dot(aRow0, point), dot(aRow1, point), dot(aRow2, point));
    vNormal = vec3(dot(aRow0.xyz, normal), dot(aRow1.xyz, normal), dot(aRow2.xyz, normal));
    vLocal = local;
    vColour = aColour;
    vSurface = aSurface;
    gl_Position = uViewProjection * vec4(vWorld, 1.0);
}
