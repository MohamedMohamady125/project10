// skybox.vs - draws the environment cube map as the scene background.
// The incoming cube position doubles as the sampling direction. The view
// matrix passed here has its translation stripped, so the sky stays infinitely
// far away and never moves relative to the camera's position (only its rotation).
#version 330 core
layout (location = 0) in vec3 aPos;

out vec3 vDir;                 // direction used to sample the cube map

uniform mat4 projection;
uniform mat4 view;            // rotation only (translation removed on the CPU)

void main()
{
    vDir = aPos;
    vec4 pos = projection * view * vec4(aPos, 1.0);
    // Force post-perspective z = w so depth = 1.0 (the far plane): the sky is
    // drawn behind everything and never occludes the scene objects.
    gl_Position = pos.xyww;
}
