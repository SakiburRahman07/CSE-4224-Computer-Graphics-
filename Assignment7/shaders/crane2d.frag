#version 330 core
out vec4 FragColor;

uniform vec3 uColor;
uniform vec3 uColor2;
uniform float uAlpha;
uniform float uGradient;

void main() {
    vec3 finalColor = mix(uColor, uColor2, gl_FragCoord.y * uGradient * 0.002);
    FragColor = vec4(finalColor, uAlpha);
}
