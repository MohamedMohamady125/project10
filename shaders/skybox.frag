// skybox.frag - samples the cube map in the view direction.
#version 330 core
in  vec3 vDir;
out vec4 FragColor;

uniform samplerCube envMap;    // the six sliced sky faces

void main()
{
    FragColor = texture(envMap, normalize(vDir));
}
