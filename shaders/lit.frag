#version 330 core
// Phong lighting (Lab 5, "6. Multiple lights"): one directional light (moonlight),
// several point lights (ceiling lamps) and one spotlight (the player's flashlight).
// Each light type has its own function; main() adds the results.
out vec4 FragColor;

in vec3 FragPos;
in vec3 Normal;
in vec2 TexCoords;

struct Material {
    sampler2D texture_diffuse1;  // the name Lab 4 mesh.h uses: "material.texture_diffuse1"
    float specularStrength;      // most downloaded models have no specular map, so one number
    float shininess;             // 2 = dull, 32 = default, 256 = glassy
};

struct DirLight {
    vec3 direction;   // the way the light travels (from the light, towards the scene)
    vec3 ambient;
    vec3 diffuse;
    vec3 specular;
    float intensity;  // 0 = off, 1 = full (I key)
};

struct PointLight {
    vec3 position;
    float constant;   // attenuation: 1 / (constant + linear*d + quadratic*d*d)
    float linear;
    float quadratic;
    vec3 ambient;
    vec3 diffuse;
    vec3 specular;
    float intensity;  // O key, flicker in horror mode
};

struct SpotLight {
    vec3 position;
    vec3 direction;
    float cutOff;       // cos(inner angle): full light inside
    float outerCutOff;  // cos(outer angle): fades to 0 between inner and outer
    float constant;
    float linear;
    float quadratic;
    vec3 ambient;
    vec3 diffuse;
    vec3 specular;
    float intensity;    // P key
};

#define MAX_POINT_LIGHTS 8

uniform Material material;
uniform DirLight dirLight;
uniform PointLight pointLights[MAX_POINT_LIGHTS];
uniform int numPointLights;     // how many of the array are in use
uniform SpotLight spotLight;
uniform vec3 viewPos;           // camera position, needed for the specular highlight

// Colour change for interactions (heart monitor): 0 = normal colour, 1 = fully tint.
uniform vec3 tint;
uniform float tintAmount;

vec3 CalcDirLight(DirLight light, vec3 normal, vec3 viewDir, vec3 texColor)
{
    vec3 lightDir = normalize(-light.direction);
    float diff = max(dot(normal, lightDir), 0.0);
    vec3 reflectDir = reflect(-lightDir, normal);
    float spec = pow(max(dot(viewDir, reflectDir), 0.0), material.shininess);

    vec3 ambient  = light.ambient * texColor;
    vec3 diffuse  = light.diffuse * diff * texColor;
    vec3 specular = light.specular * spec * material.specularStrength;
    return (ambient + diffuse + specular) * light.intensity;
}

vec3 CalcPointLight(PointLight light, vec3 normal, vec3 fragPos, vec3 viewDir, vec3 texColor)
{
    vec3 lightDir = normalize(light.position - fragPos);
    float diff = max(dot(normal, lightDir), 0.0);
    vec3 reflectDir = reflect(-lightDir, normal);
    float spec = pow(max(dot(viewDir, reflectDir), 0.0), material.shininess);

    float distance = length(light.position - fragPos);
    float attenuation = 1.0 / (light.constant + light.linear * distance + light.quadratic * distance * distance);

    vec3 ambient  = light.ambient * texColor;
    vec3 diffuse  = light.diffuse * diff * texColor;
    vec3 specular = light.specular * spec * material.specularStrength;
    return (ambient + diffuse + specular) * attenuation * light.intensity;
}

vec3 CalcSpotLight(SpotLight light, vec3 normal, vec3 fragPos, vec3 viewDir, vec3 texColor)
{
    vec3 lightDir = normalize(light.position - fragPos);
    float diff = max(dot(normal, lightDir), 0.0);
    vec3 reflectDir = reflect(-lightDir, normal);
    float spec = pow(max(dot(viewDir, reflectDir), 0.0), material.shininess);

    float distance = length(light.position - fragPos);
    float attenuation = 1.0 / (light.constant + light.linear * distance + light.quadratic * distance * distance);

    // Soft edge (Lab 5 5.3): theta and the cut-offs are cosines, so bigger = closer to the centre.
    float theta = dot(lightDir, normalize(-light.direction));
    float epsilon = light.cutOff - light.outerCutOff;
    float cone = clamp((theta - light.outerCutOff) / epsilon, 0.0, 1.0);

    vec3 ambient  = light.ambient * texColor;
    vec3 diffuse  = light.diffuse * diff * texColor * cone;
    vec3 specular = light.specular * spec * material.specularStrength * cone;
    return (ambient + diffuse + specular) * attenuation * light.intensity;
}

void main()
{
    vec3 norm = normalize(Normal);
    vec3 viewDir = normalize(viewPos - FragPos);
    vec3 texColor = texture(material.texture_diffuse1, TexCoords).rgb;

    vec3 result = CalcDirLight(dirLight, norm, viewDir, texColor);
    for (int i = 0; i < numPointLights; i++)
        result += CalcPointLight(pointLights[i], norm, FragPos, viewDir, texColor);
    result += CalcSpotLight(spotLight, norm, FragPos, viewDir, texColor);

    result = mix(result, tint, tintAmount);
    FragColor = vec4(result, 1.0);
}
