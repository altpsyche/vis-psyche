// VizEngine/src/VizEngine/Renderer/LightManager.cpp
// Chapter 44: Light Management & SSBOs

#include "LightManager.h"
#include "VizEngine/Core/Scene.h"
#include "VizEngine/Log.h"

namespace VizEngine
{
    LightManager::LightManager()
        : m_SSBO(std::make_unique<ShaderStorageBuffer>())
    {
    }

    void LightManager::Collect(const Scene& scene)
    {
        const auto& registry = scene.GetRegistry();

        ClearDirectionalLight();
        int count = 0;
        for (auto [entity, light] : registry.view<const DirectionalLight>(entt::exclude<Inactive>).each())
        {
            if (count++ == 0)
                SetDirectionalLight(light);
        }
        if (count > 1 && count != m_DirLightCount)
            VP_CORE_WARN("{} directional lights are active, only the first one counts", count);
        m_DirLightCount = count;

        ClearPointLights();
        for (auto [entity, world, light] :
            registry.view<const WorldTransform, const PointLight>(entt::exclude<Inactive>).each())
        {
            AddPointLight(world.GetPosition(), light);
        }
    }

    void LightManager::AddPointLight(const glm::vec3& position, const PointLight& light)
    {
        // Convert PointLight → GPUPointLight (std430).
        GPUPointLight gpu;
        gpu.Position  = glm::vec4(position, light.GetRange());
        gpu.Color     = glm::vec4(light.Diffuse, 0.0f);  // PBR uses diffuse as radiance
        gpu.Constant  = light.Constant;
        gpu.Linear    = light.Linear;
        gpu.Quadratic = light.Quadratic;
        m_PointLights.push_back(gpu);
        m_Dirty = true;
    }

    void LightManager::ClearPointLights()
    {
        m_PointLights.clear();
        m_Dirty = true;
    }

    void LightManager::SetDirectionalLight(const DirectionalLight& light)
    {
        m_DirLight = light;
        m_HasDirLight = true;
        m_Dirty = true;
    }

    void LightManager::ClearDirectionalLight()
    {
        m_HasDirLight = false;
        m_DirLight = DirectionalLight{};
        m_Dirty = true;
    }

    void LightManager::Upload()
    {
        if (!m_Dirty)
            return;

        if (m_PointLights.empty())
        {
            // Upload a single zero-filled light so the SSBO is never empty.
            // The shader uses u_PointLightCount to skip the loop — this is safe.
            GPUPointLight empty{};
            m_SSBO->SetData(&empty, sizeof(GPUPointLight));
        }
        else
        {
            m_SSBO->SetData(m_PointLights.data(), m_PointLights.size() * sizeof(GPUPointLight));
        }

        m_Dirty = false;
    }

    void LightManager::Bind(unsigned int bindingPoint) const
    {
        m_SSBO->Bind(bindingPoint);
    }
}
