vec3 CookTorranceBRDF(float D, vec3 F, float G, vec3 w_o, vec3 w_i, vec3 n) {
    // add small number to prevent divide-by-zero
    return (D * F * G) /
           (4.0 * max(dot(n, w_o), 0.0) * max(dot(n, w_i), 0.0) + 0.0001);
}

/* Normal Distribution Functions -------------------------------------------- */

float TrowbridgeReitzGGX(vec3 normal, vec3 halfway, float roughness) {
    const float PI = 3.141592653589793238462643383279502884;

    normal = normalize(normal);
    halfway = normalize(halfway);

    // based on surface roughness, angle between normal and incoming light
    float alpha2 = roughness * roughness;
    float normDotHalf = max(dot(normal, halfway), 0.0); // stay in positive hemisphere
    float normDotHalf2 = normDotHalf * normDotHalf;

    float denom = normDotHalf2 * (alpha2 - 1.0) + 1.0;
    denom = PI * denom * denom;

    return alpha2 / denom;
}

/* Geometry Functions ------------------------------------------------------- */

float SchlickGGX(vec3 normal, vec3 view, float roughnessMapped) {
    float normDotView = max(dot(normal, view), 0.0);

    return normDotView /
           (normDotView * (1 - roughnessMapped) + roughnessMapped);
}

float SmithGeometry(vec3 normal, vec3 view, vec3 light, float roughness) {
    normal = normalize(normal);
    view = normalize(view);
    light = normalize(light);

    // remap roughness for direct lighting
    float r = roughness + 1.0;
    float k = (r * r) / 8.0;

    return SchlickGGX(normal, view, k) * // geometry obstruction
           SchlickGGX(normal, light, k); // geometry shadowing
}

/* Fresnel Equations -------------------------------------------------------- */

vec3 FresnelSchlick(vec3 halfway, vec3 view, vec3 F_0) {
    return F_0 + (1.0 - F_0) * pow(1.0 - max(dot(halfway, view), 0.0), 5.0);
}

vec3 FresnelSchlickRoughness(vec3 halfway, vec3 view, vec3 F_0, float roughness) {
    return F_0 + ((max(vec3(1.0 - roughness), F_0)) - F_0) *
                 pow(1.0 - max(dot(halfway, view), 0.0), 5.0);
}
