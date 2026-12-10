// ground.vs - vertex stage for the image-textured checkerboard ground plane.
#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec2 aTexCoord;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

out vec3 vWorldPos;
out vec3 vNormal;
out vec2 vUV;

void main()
{
    vec4 world = model * vec4(aPos, 1.0);
    vWorldPos  = world.xyz;
    vNormal    = aNormal;
    vUV        = aTexCoord;
    gl_Position = projection * view * world;
}
