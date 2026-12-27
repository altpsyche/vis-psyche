// VizEngine/src/VizEngine/Renderer/LightManager.h
// Chapter 44: Light Management & SSBOs — owns scene lights and streams point lights
// to the GPU via a Shader Storage Buffer Object.
// Chapter 46: Position.w carries the range of the light.
// Chapter 52: Collects the lights of a scene.
// Chapter 58c: Warns when a scene has two suns.

#pragma once

#include "VizEngine/Core.h"
#include "VizEngine/Core/Light.h"
#include "VizEngine/OpenGL/ShaderStorageBuffer.h"
#include "glm.hpp"
#include <vector>
#include <memory>

namespace VizEngine
{
    class Scene;

    /**
     * GPU-side point light struct matching GLSL std430 layout.
     *
     * std430 aligns a vec3 to 16 bytes but gives it a size of 12, so a vec3 or vec4 after
     * it starts 4 bytes later than in C++, while a float moves into the gap.
     * A vec4 has size and alignment 16, so both layouts agree.
     *
     * Size: 2 × vec4 (32 B) + 3 × float + pad (16 B) = 48 bytes per light.
     * The GLSL counterpart (layout(std430)) produces the same 48-byte stride.
     */
    struct GPUPointLight
    {
        glm::vec4 Position;   // xyz = world position, w = range (Chapter 46)
        glm::vec4 Color;      // xyz = diffuse radiance,  w unused
        float Constant;
        float Linear;
        float Quadratic;
        float _pad = 0.0f;
    };
    static_assert(sizeof(GPUPointLight) == 48, "GPUPointLight must be 48 bytes for std430 compatibility");

    /**
     * LightManager gathers the lights of a frame and handles GPU upload.
     *
     * Responsibilities:
     *   - Stores DirectionalLight (value, not pointer — no dangling risk)
     *   - Stores an arbitrary number of PointLights (vector, no fixed cap)
     *   - Converts PointLight → GPUPointLight and uploads to SSBO on demand
     *   - Collects the lights of a scene (Chapter 52)
     *   - Dirty flag: skips re-upload when lights haven't changed
     *
     * SceneRenderer owns one LightManager and calls Collect(), Upload() and Bind() each frame
     * before dispatching to the active render path.
     */
    class VizEngine_API LightManager
    {
    public:
        LightManager();

        // =====================================================================
        // Mutation (each sets m_Dirty = true)
        // =====================================================================

        /**
         * Replace all lights by those of the scene that are not disabled (Chapter 52).
         * There is one shadow map, so only the first directional light counts.
         *
         * SceneRenderer calls this every frame. The functions below are for code that uses
         * a LightManager without a SceneRenderer.
         */
        void Collect(const Scene& scene);

        void AddPointLight(const glm::vec3& position, const PointLight& light);
        void ClearPointLights();
        void SetDirectionalLight(const DirectionalLight& light);
        void ClearDirectionalLight();

        // =====================================================================
        // Accessors
        // =====================================================================

        const DirectionalLight& GetDirectionalLight() const { return m_DirLight; }
        bool HasDirectionalLight() const { return m_HasDirLight; }
        int  GetPointLightCount() const  { return static_cast<int>(m_PointLights.size()); }

        // =====================================================================
        // GPU operations (called by SceneRenderer once per frame)
        // =====================================================================

        /**
         * Upload the point lights to the SSBO.
         * No-op if nothing changed since last Upload().
         */
        void Upload();

        /**
         * Bind the SSBO to a numbered binding point.
         * Must match `layout(std430, binding = N)` in the shader.
         * Default binding point 0 matches the defaultlit.shader LightBuffer block.
         */
        void Bind(unsigned int bindingPoint = 0) const;

    private:
        DirectionalLight         m_DirLight;
        bool                     m_HasDirLight = false;
        int                      m_DirLightCount = 0;  // Active ones in the last frame (Chapter 58c)

        std::vector<GPUPointLight> m_PointLights;

        std::unique_ptr<ShaderStorageBuffer> m_SSBO;
        bool m_Dirty = true;
    };
}
