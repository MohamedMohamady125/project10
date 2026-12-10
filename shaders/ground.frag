// ground.frag - procedural black/white checkerboard, diffuse-lit.
// The reference surface required by the resource guide: the three mapped objects
// rest on it so the fly-by camera has a ground plane to navigate across.
#version 330 core
in  vec3 vWorldPos;
in  vec3 vNormal;
out vec4 FragColor;

uniform vec3 lightPos;
uniform vec3 viewPos;

void main()
{
    float sq = 4.0;    // size of one checker square in world units
    float c  = mod(floor(vWorldPos.x / sq) + floor(vWorldPos.z / sq), 2.0);
    vec3 base = mix(vec3(0.10), vec3(0.92), c);

    vec3  N = normalize(vNormal);
    vec3  L = normalize(lightPos - vWorldPos);
    float diff = max(dot(N, L), 0.0);

    vec3 color = base * (0.40 + 0.60 * diff);
    FragColor  = vec4(color, 1.0);
}
