// envmap.frag - Environment Mapping (Cube Mapping) for the SPHERE.
//
// The sphere acts like a polished chrome ball: for each fragment we reflect the
// eye-to-surface ray about the surface normal and read the colour the cube map
// stores in that direction (reflect()). A Schlick Fresnel term makes grazing
// angles more mirror-like than head-on angles, and a faint refraction lookup
// (Snell's law via refract(), air->glass n = 1.33) gives the ball a glassy core
// instead of a flat mirror. This is the classic "reflection/refraction off a
// cube map" model (Blinn & Newell, 1976; Greene, 1986).
#version 330 core
in  vec3 vWorldPos;
in  vec3 vNormal;
out vec4 FragColor;

uniform vec3        viewPos;
uniform samplerCube envMap;

void main()
{
    vec3 N = normalize(vNormal);
    vec3 I = normalize(vWorldPos - viewPos);     // incident eye ray

    vec3 R = reflect(I, N);                       // mirror reflection direction
    vec3 reflCol = texture(envMap, R).rgb;

    vec3 T = refract(I, N, 1.0 / 1.33);           // refraction through "glass"
    vec3 refrCol = texture(envMap, T).rgb;

    // Schlick Fresnel: F0 ~ 0.25 at normal incidence, -> 1 at grazing angles.
    float fres = 0.25 + 0.75 * pow(1.0 - max(dot(-I, N), 0.0), 3.0);

    vec3 col = mix(refrCol, reflCol, fres);
    FragColor = vec4(col, 1.0);
}
