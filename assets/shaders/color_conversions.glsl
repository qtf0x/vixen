vec3 gammaCorrectLinearToSrgb(const in vec3 c) {
    const bvec3 leq = lessThanEqual(c, vec3(0.0031308));
    const vec3 correctLow = 12.92 * c;
    const vec3 correctHigh = 1.055 * pow(c, vec3(1.0 / 2.4)) - vec3(0.055);

    return mix(correctHigh, correctLow, leq);
}

/* Reinhard tone-mapping operator ------------------------------------------- */

vec3 toneMapReinhard(const in vec3 c) {
    return c / (c + vec3(1.0));
}

/* ACES tone-mapping operator ----------------------------------------------- */

const mat3 ACES_INPUT_MTX =
{
    {0.59719, 0.35458, 0.04823},
    {0.07600, 0.90834, 0.01566},
    {0.02840, 0.13383, 0.83777},
};

const mat3 ACES_OUTPUT_MTX =
{
    { 1.60475, -0.53108, -0.07367},
    {-0.10208,  1.10813, -0.00605},
    {-0.00327, -0.07276,  1.07602}
};

vec3 rttAndOdtFit(const in vec3 c) {
    const vec3 a = c * (c + 0.0245786) - 0.000090537;
    const vec3 b = c * (0.983729 * c + 0.4329510) + 0.238081;
    return a / b;
}

vec3 toneMapAcesFitted(const in vec3 c) {
    return ACES_OUTPUT_MTX * rttAndOdtFit(ACES_INPUT_MTX * c);
}

/* Uncharted 2 tone-mapping operator ---------------------------------------- */

vec3 toneMapUncharted2Partial(const in vec3 c) {
    const float A = 0.15;
    const float B = 0.50;
    const float C = 0.10;
    const float D = 0.20;
    const float E = 0.02;
    const float F = 0.30;
    return ((c*(A*c+C*B)+D*E)/(c*(A*c+B)+D*F))-E/F;
}

vec3 toneMapUncharted2(const in vec3 c) {
    const float exposureBias = 2.0;
    const vec3 curr = toneMapUncharted2Partial(c * exposureBias);

    const vec3 W = vec3(11.2);
    const vec3 whiteScale = vec3(1.0) / toneMapUncharted2Partial(W);
    return curr * whiteScale;
}
