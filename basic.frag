#version 330 core
out vec4 FragColor;

in vec3 chNormal;  
in vec3 chFragPos;  
in vec2 chUV;
  
uniform vec3 uLightPos; 
uniform vec3 uViewPos; 
uniform vec3 uLightColor;

uniform vec3 uDiffuseColor;
uniform bool uHasDiffuseMap;
uniform vec3 uSpecularColor;
uniform float uShininess;
uniform float uOpacity;

uniform sampler2D uDiffMap1;

void main()
{    
    vec3 albedo;

    if (uHasDiffuseMap)
        albedo = texture(uDiffMap1, chUV).rgb;
    else
        albedo = vec3(0.037001, 0.252943, 0.158654);
    // Ambient
    float ambientStrength = 0.1;
    vec3 ambient = ambientStrength * uLightColor;

    // Diffuse
    vec3 norm = normalize(chNormal);
    vec3 lightDir = normalize(uLightPos - chFragPos);
    float diff = max(dot(norm, lightDir), 0.0);
    vec3 diffuse = diff * uLightColor;

    // Specular
    vec3 viewDir = normalize(uViewPos - chFragPos);
    vec3 reflectDir = reflect(-lightDir, norm);
    float spec = pow(max(dot(viewDir, reflectDir), 0.0), uShininess);
    vec3 specular = uSpecularColor * spec;

    // Final
    vec3 color =
        albedo * (ambient + diffuse) +
        specular;

    FragColor = vec4(color, 1);

}

