#include "Scene.h"
#include <glad/glad.h>

namespace VizEngine
{
	entt::entity Scene::Add(std::shared_ptr<Mesh> mesh, const std::string& name)
	{
		const entt::entity entity = m_Registry.create();
		auto& obj = m_Registry.emplace<SceneObject>(entity, mesh);
		obj.Name = name;
		return entity;
	}

	void Scene::Remove(entt::entity entity)
	{
		if (m_Registry.valid(entity))
			m_Registry.destroy(entity);
	}

	void Scene::Clear()
	{
		// Not m_Registry = {}: a new registry would count from the start, and old handles would seem valid again
		m_Registry.clear();
	}

	void Scene::Update(float deltaTime)
	{
		// Placeholder for future animation/physics updates
		// For now, this can be used by applications to implement custom update logic
		(void)deltaTime; // Suppress unused parameter warning
	}

	void Scene::Render(Renderer& renderer, Shader& shader, const Camera& camera)
	{
		shader.Bind();

		// Explicitly set the main texture to slot 0 (prevents issues if textures bound to other slots)
		shader.SetInt("u_MainTex", 0);

		for (auto [entity, obj] : m_Registry.view<SceneObject>().each())
		{
			// Skip inactive or invalid objects
			if (!obj.Active) continue;
			if (!obj.MeshPtr) continue;
			if (obj.InstanceCount > 0) continue;  // Needs a shader that reads the instance buffer (Chapter 35)

			// Calculate matrices
			glm::mat4 model = obj.ObjectTransform.GetModelMatrix();
			glm::mat4 mvp = camera.GetViewProjectionMatrix() * model;

			// Set uniforms - both MVP and Model (for lighting)
			shader.SetMatrix4fv("u_MVP", mvp);
			shader.SetMatrix4fv("u_Model", model);
			shader.SetVec4("u_ObjectColor", obj.Color);
			shader.SetFloat("u_Roughness", obj.Roughness);

			// Draw the object
			// Bind per-object texture if available
			if (obj.TexturePtr)
			{
				obj.TexturePtr->Bind();
			}
			else
			{
				// Unbind texture for objects without textures (slot 0, another slot may be active)
				glActiveTexture(GL_TEXTURE0);
				glBindTexture(GL_TEXTURE_2D, 0);
			}
			renderer.Draw(obj.MeshPtr->GetVertexArray(), obj.MeshPtr->GetIndexBuffer(), shader);
		}
	}
}

