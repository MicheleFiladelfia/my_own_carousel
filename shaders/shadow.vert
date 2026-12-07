#version 330 core

layout (location = 0) in vec3 aPosition;

uniform mat4 uLightSpaceMatrix;
uniform mat4 uModel;

void main(void) {
    gl_Position = uLightSpaceMatrix * uModel * vec4(aPosition, 1.0);
}

