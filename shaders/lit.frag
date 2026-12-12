#version 330 core
// shaders/lit.frag - the lighting shader (fragment): the colour of every pixel of every object.
// Used for all scene objects (with lit.vert) and the player (with skinned.vert).
// The light VALUES (positions, colours, brightness) are sent from render/Lights.h every frame.
//
// Phong lighting (Lab 5, "6. Multiple lights"): one directional light (moonlight),
// several point lights (ceiling lamps) and one spotlight (the player's flashlight).
// Each light type has its own function; main() adds the results.
out vec4 FragColor;   // the pixel's final colour

in vec3 FragPos;      // the pixel's position in the world (from the vertex shader)
in vec3 Normal;       // the surface direction there
in vec2 TexCoords;    // where to read the texture

// ---- MATERIAL (shininess / specular are set in main.cpp, in the draw step) ----
struct Material {
    sampler2D texture_diffuse1;  // the name Lab 4 mesh.h uses: "material.texture_diffuse1"
    float specularStrength;      // most downloaded models have no specular map, so one number
    float shininess;             // 2 = dull, 32 = default, 256 = glassy
};

// ---- MOONLIGHT (directional light) ----
struct DirLight {
    vec3 direction;   // the way the light travels (from the light, towards the scene)
    vec3 ambient;     // light everywhere
    vec3 diffuse;     // light on surfaces facing it
    vec3 specular;    // shine
    float intensity;  // 0 = off, 1 = full (I key)
};

// ---- LAMPS (point lights) ----
struct PointLight {
    vec3 position;    // where the lamp is
    float constant;   // attenuation: 1 / (constant + linear*d + quadratic*d*d)
    float linear;
    float quadratic;
    vec3 ambient;
    vec3 diffuse;
    vec3 specular;
    float intensity;  // O key, flicker in horror mode
};

// ---- FLASHLIGHT (spotlight) ----
struct SpotLight {
    vec3 position;      // where the flashlight is (the camera)
    vec3 direction;     // where it points
    float cutOff;       // cos(inner angle): full light inside
    float outerCutOff;  // cos(outer angle): fades to 0 between inner and outer
    float constant;     // attenuation terms (how far it reaches)
    float linear;
    float quadratic;
    vec3 ambient;
    vec3 diffuse;
    vec3 specular;
    float intensity;    // P key
};

#define MAX_POINT_LIGHTS 8   // most lamps at once (same as render/Lights.h)

uniform Material material;                          // the object's material
uniform DirLight dirLight;                          // the moonlight
uniform PointLight pointLights[MAX_POINT_LIGHTS];   // the lamps
uniform int numPointLights;     // how many of the array are in use
uniform SpotLight spotLight;                        // the flashlight
uniform vec3 viewPos;           // camera position, needed for the specular highlight

// Colour change for interactions (heart monitor): 0 = normal colour, 1 = fully tint.
uniform vec3 tint;           // the colour to change to
uniform float tintAmount;    // how much (0..1)

// ---- LIGHT TYPES: each returns that light's colour on this pixel = ambient + diffuse + specular ----
// Moonlight on this pixel.
vec3 CalcDirLight(DirLight light, vec3 normal, vec3 viewDir, vec3 texColor)
{
    vec3 lightDir = normalize(-light.direction);                                  // towards the light
    float diff = max(dot(normal, lightDir), 0.0);                                 // diffuse: how directly the surface faces it
    vec3 reflectDir = reflect(-lightDir, normal);                                 // the light bounced off the surface
    float spec = pow(max(dot(viewDir, reflectDir), 0.0), material.shininess);     // specular: how close the bounce is to the eye

    vec3 ambient  = light.ambient * texColor;
    vec3 diffuse  = light.diffuse * diff * texColor;
    vec3 specular = light.specular * spec * material.specularStrength;
    return (ambient + diffuse + specular) * light.intensity;
}

// One lamp on this pixel (weaker with distance).
vec3 CalcPointLight(PointLight light, vec3 normal, vec3 fragPos, vec3 viewDir, vec3 texColor)
{
    vec3 lightDir = normalize(light.position - fragPos);                          // towards the lamp
    float diff = max(dot(normal, lightDir), 0.0);                                 // diffuse factor
    vec3 reflectDir = reflect(-lightDir, normal);
    float spec = pow(max(dot(viewDir, reflectDir), 0.0), material.shininess);     // specular factor

    float distance = length(light.position - fragPos);                            // distance to the lamp
    float attenuation = 1.0 / (light.constant + light.linear * distance + light.quadratic * distance * distance);   // fade with distance

    vec3 ambient  = light.ambient * texColor;
    vec3 diffuse  = light.diffuse * diff * texColor;
    vec3 specular = light.specular * spec * material.specularStrength;
    return (ambient + diffuse + specular) * attenuation * light.intensity;
}

// The flashlight on this pixel (only inside its cone).
vec3 CalcSpotLight(SpotLight light, vec3 normal, vec3 fragPos, vec3 viewDir, vec3 texColor)
{
    vec3 lightDir = normalize(light.position - fragPos);                          // towards the flashlight
    float diff = max(dot(normal, lightDir), 0.0);
    vec3 reflectDir = reflect(-lightDir, normal);
    float spec = pow(max(dot(viewDir, reflectDir), 0.0), material.shininess);

    float distance = length(light.position - fragPos);
    float attenuation = 1.0 / (light.constant + light.linear * distance + light.quadratic * distance * distance);

    // Soft edge (Lab 5 5.3): theta and the cut-offs are cosines, so bigger = closer to the centre.
    float theta = dot(lightDir, normalize(-light.direction));                    // angle from the beam's centre (as a cosine)
    float epsilon = light.cutOff - light.outerCutOff;                             // width of the soft edge
    float cone = clamp((theta - light.outerCutOff) / epsilon, 0.0, 1.0);          // 1 inside, 0 outside, fading between

    vec3 ambient  = light.ambient * texColor;
    vec3 diffuse  = light.diffuse * diff * texColor * cone;
    vec3 specular = light.specular * spec * material.specularStrength * cone;
    return (ambient + diffuse + specular) * attenuation * light.intensity;
}

// ---- MAIN ----
void main()
{
    vec3 norm = normalize(Normal);                                        // surface direction (length 1)
    vec3 viewDir = normalize(viewPos - FragPos);                          // towards the camera
    vec3 texColor = texture(material.texture_diffuse1, TexCoords).rgb;    // the object's own colour from its texture

    // Turn a light type off for a test - comment out its line below
    // (moonlight = CalcDirLight, lamps = CalcPointLight, flashlight = CalcSpotLight).
    vec3 result = CalcDirLight(dirLight, norm, viewDir, texColor);       // moonlight
    for (int i = 0; i < numPointLights; i++)
        result += CalcPointLight(pointLights[i], norm, FragPos, viewDir, texColor);   // + every lamp
    result += CalcSpotLight(spotLight, norm, FragPos, viewDir, texColor);             // + flashlight

    // Colour change (tint) - objects set tint / tintAmount before drawing (e.g. the heart monitor).
    result = mix(result, tint, tintAmount);
    FragColor = vec4(result, 1.0);                                        // final colour, fully opaque
}
