vec3 cubemapView(const in ivec2 texCoord, const in int layer,
                 const in ivec2 faceSize) {
    vec3 viewDir = vec3(texCoord - (faceSize / 2.0), 0.0);
    const float radius = faceSize.x / 2.0;

    // find view direction based on image layer
    switch (layer) {
        case 0: // negative X
        viewDir.z = -viewDir.x;
        viewDir.x = -radius;
        break;
        case 1: // positive X
        viewDir.z = viewDir.x;
        viewDir.x = radius;
        break;
        case 2: // negative Y
        viewDir.z = viewDir.y;
        viewDir.x *= -1;
        viewDir.y = -radius;
        break;
        case 3: // positive Y
        viewDir.z = -viewDir.y;
        viewDir.x *= -1;
        viewDir.y = radius;
        break;
        case 4: // negative Z
        viewDir.x *= -1.0;
        viewDir.z = radius;
        break;
        case 5: // positive Z
        viewDir.z = -radius;
        break;
    }

    return normalize(viewDir);
}
