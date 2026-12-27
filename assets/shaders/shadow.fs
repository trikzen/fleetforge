// The shadow map only keeps depth, which is written by itself. The colour is never looked at, but
// browsers want one.
out vec4 fragColour;
void main() {
    fragColour = vec4(1.0);
}
