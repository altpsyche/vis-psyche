#include "Scene.h"
#include <glad/glad.h>
#include <cmath>

namespace VizEngine
{
	entt::entity Scene::Create(const std::string& name)
	{
		const entt::entity entity = m_Registry.create();
		m_Registry.emplace<Name>(entity, name);
		return entity;
	}

	entt::entity Scene::Add(std::shared_ptr<Mesh> mesh, const std::string& name)
	{
		const entt::entity entity = Create(name);
		m_Registry.emplace<Transform>(entity);
		m_Registry.emplace<MeshRenderer>(entity, mesh);
		return entity;
	}

	void Scene::Remove(entt::entity entity)
	{
		if (m_Registry.valid(entity))
			m_Registry.destroy(entity);
	}

	void Scene::SetEnabled(entt::entity entity, bool enabled)
	{
		// Both calls are fine if the entity is already in that state. emplace() would not be
		if (enabled)
			m_Registry.remove<Disabled>(entity);
		else
			m_Registry.emplace_or_replace<Disabled>(entity);
	}

	Camera Scene::GetCamera(entt::entity entity, float aspectRatio) const
	{
		// A minimized window has the size 0x0, which gives no usable ratio
		if (!std::isfinite(aspectRatio) || aspectRatio <= 0.0f)
			aspectRatio = 1.0f;

		if (!m_Registry.valid(entity) || !m_Registry.all_of<Transform, CameraLens>(entity))
			return Camera(45.0f, aspectRatio);

		const auto& transform = m_Registry.get<Transform>(entity);
		const auto& lens = m_Registry.get<CameraLens>(entity);

		Camera camera(lens.FOV, aspectRatio, lens.NearPlane, lens.FarPlane);
		camera.SetPosition(transform.Position);

		// A positive pitch looks up, a positive rotation around x turns +Z down.
		// Straight up or down the camera would not know where its right side is
		camera.SetRotation(glm::clamp(-transform.Rotation.x, -1.5f, 1.5f), transform.Rotation.y);
		return camera;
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

		// Instances need a shader that reads the instance buffer (Chapter 35)
		for (auto [entity, transform, object] :
			m_Registry.view<Transform, MeshRenderer>(entt::exclude<Instances, Disabled>).each())
		{
			if (!object.MeshPtr) continue;

			// Calculate matrices
			glm::mat4 model = transform.GetModelMatrix();
			glm::mat4 mvp = camera.GetViewProjectionMatrix() * model;

			// Set uniforms - both MVP and Model (for lighting)
			shader.SetMatrix4fv("u_MVP", mvp);
			shader.SetMatrix4fv("u_Model", model);
			shader.SetVec4("u_ObjectColor", object.Surface.BaseColor);
			shader.SetFloat("u_Roughness", object.Surface.Roughness);

			// Draw the object
			// Bind per-object texture if available
			if (object.Surface.BaseColorTexture)
			{
				object.Surface.BaseColorTexture->Bind();
			}
			else
			{
				// Unbind texture for objects without textures (slot 0, another slot may be active)
				glActiveTexture(GL_TEXTURE0);
				glBindTexture(GL_TEXTURE_2D, 0);
			}
			renderer.Draw(object.MeshPtr->GetVertexArray(), object.MeshPtr->GetIndexBuffer(), shader);
		}
	}
}

