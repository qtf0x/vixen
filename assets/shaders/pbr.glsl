#define PI 3.141592653589793238462643383279502884

/* Normal Distribution Functions -------------------------------------------- */

float TrowbridgeReitzGGX(vec3 normal, vec3 halfway, float roughness) {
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

float SmithGeometry(vec3 normal, vec3 view, vec3 light, float roughnessMapped) {
    normal = normalize(normal);
    view = normalize(view);
    light = normalize(light);

    return SchlickGGX(normal, view, roughnessMapped) * // geometry obstruction
           SchlickGGX(normal, light, roughnessMapped); // geometry shadowing
}

/* Fresnel Equations -------------------------------------------------------- */

vec3 FresnelSchlick(vec3 halfway, vec3 view, vec3 F_0) {
    return F_0 + (1.0 - F_0) * pow(1.0 - max(dot(halfway, view), 0.0), 5.0);
}
