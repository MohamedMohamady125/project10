// ground.frag - image-textured black/white checkerboard, diffuse-lit.
//
// The checkerboard is a real sampled texture (textures/checker.png), tiled
// across the horizontal ground plane with GL_REPEAT and mip-mapped so the
// squares stay clean into the distance. The three mapped objects rest on it so
// the fly-by camera has a textured reference surface to navigate across.
#version 330 core
in  vec3 vWorldPos;
in  vec3 vNormal;
in  vec2 vUV;
out vec4 FragColor;

uniform sampler2D checkerMap;
uniform float     uvRepeat;    // how many times the 2x2 checker tile repeats
uniform vec3      lightPos;
uniform vec3      viewPos;

void main()
{
    vec3 base = texture(checkerMap, vUV * uvRepeat).rgb;

    vec3  N = normalize(vNormal);
    vec3  L = normalize(lightPos - vWorldPos);
    float diff = max(dot(N, L), 0.0);

    vec3 color = base * (0.45 + 0.55 * diff);
    FragColor  = vec4(color, 1.0);
}
