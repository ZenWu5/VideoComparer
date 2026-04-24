#version 330 core

in vec2 vTexCoord;
out vec4 fragColor;

uniform sampler2D yPlaneA;
uniform sampler2D uPlaneA;
uniform sampler2D vPlaneA;
uniform sampler2D yPlaneB;
uniform sampler2D uPlaneB;
uniform sampler2D vPlaneB;
uniform int mode;
uniform float zoom;
uniform vec2 pan;
uniform float viewportAspect;
uniform float frameAspectA;
uniform float frameAspectB;

vec3 sampleYuv(sampler2D yPlane, sampler2D uPlane, sampler2D vPlane, vec2 uv)
{
    float y = texture(yPlane, uv).r;
    float u = texture(uPlane, uv).r - 0.5;
    float v = texture(vPlane, uv).r - 0.5;

    mat3 yuvToRgb = mat3(
        1.0, 1.0, 1.0,
        0.0, -0.344136, 1.772,
        1.402, -0.714136, 0.0
    );

    return clamp(yuvToRgb * vec3(y, u, v), 0.0, 1.0);
}

bool fitUv(vec2 localUv, float paneAspect, float frameAspect, out vec2 fittedUv)
{
    fittedUv = localUv;

    if (paneAspect > frameAspect)
    {
        float usedWidth = frameAspect / paneAspect;
        float margin = (1.0 - usedWidth) * 0.5;
        if (localUv.x < margin || localUv.x > 1.0 - margin)
        {
            return false;
        }
        fittedUv.x = (localUv.x - margin) / usedWidth;
        return true;
    }

    float usedHeight = paneAspect / frameAspect;
    float margin = (1.0 - usedHeight) * 0.5;
    if (localUv.y < margin || localUv.y > 1.0 - margin)
    {
        return false;
    }
    fittedUv.y = (localUv.y - margin) / usedHeight;
    return true;
}

bool applyViewTransform(vec2 uv, out vec2 transformedUv)
{
    transformedUv = (uv - vec2(0.5)) / zoom + vec2(0.5) + pan;
    return transformedUv.x >= 0.0 && transformedUv.x <= 1.0 && transformedUv.y >= 0.0 && transformedUv.y <= 1.0;
}

void main()
{
    if (mode == 1)
    {
        vec2 fittedUv;
        vec2 transformedUv;
        if (!fitUv(vTexCoord, viewportAspect, frameAspectA, fittedUv) || !applyViewTransform(fittedUv, transformedUv))
        {
            fragColor = vec4(0.02, 0.02, 0.02, 1.0);
            return;
        }

        vec3 colorA = sampleYuv(yPlaneA, uPlaneA, vPlaneA, transformedUv);
        vec3 colorB = sampleYuv(yPlaneB, uPlaneB, vPlaneB, transformedUv);
        fragColor = vec4(abs(colorA - colorB), 1.0);
        return;
    }

    float paneAspect = viewportAspect * 0.5;
    vec2 localUv;
    vec2 fittedUv;
    vec2 transformedUv;

    if (vTexCoord.x < 0.5)
    {
        localUv = vec2(vTexCoord.x * 2.0, vTexCoord.y);
        if (!fitUv(localUv, paneAspect, frameAspectA, fittedUv) || !applyViewTransform(fittedUv, transformedUv))
        {
            fragColor = vec4(0.02, 0.02, 0.02, 1.0);
            return;
        }

        fragColor = vec4(sampleYuv(yPlaneA, uPlaneA, vPlaneA, transformedUv), 1.0);
    }
    else
    {
        localUv = vec2((vTexCoord.x - 0.5) * 2.0, vTexCoord.y);
        if (!fitUv(localUv, paneAspect, frameAspectB, fittedUv) || !applyViewTransform(fittedUv, transformedUv))
        {
            fragColor = vec4(0.02, 0.02, 0.02, 1.0);
            return;
        }

        fragColor = vec4(sampleYuv(yPlaneB, uPlaneB, vPlaneB, transformedUv), 1.0);
    }
}
