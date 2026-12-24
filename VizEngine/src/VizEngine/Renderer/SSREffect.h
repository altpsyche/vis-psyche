// VizEngine/src/VizEngine/Renderer/SSREffect.h
// Chapter 49: Screen-space reflections from the depth, the normals and the color of the last frame.

#pragma once

#include "VizEngine/Core.h"
#include "glm.hpp"
#include <memory>

namespace VizEngine
{
	class Camera;
	class Framebuffer;
	class FullscreenQuad;
	class Renderer;
	class Shader;
	class Texture;

	/**
	 * Finds what each pixel would reflect if it were a mirror.
	 *
	 * The result replaces the reflection of the environment map in the lighting shaders, so it must
	 * be ready before the lighting starts. The color of this frame does not exist then, so the
	 * effect keeps a copy of the last one. That copy belongs to one camera: use one object per view.
	 */
	class VizEngine_API SSREffect
	{
	public:
		SSREffect(int width, int height);
		~SSREffect() = default;

		/**
		 * @param depth Finished depth of the opaque objects
		 * @param normals World-space normals, alpha 0 for the background
		 * @return Color times confidence, and the confidence in alpha. The mipmaps hold blurred versions.
		 *         Null without a last frame or on failure. Belongs to this object
		 */
		std::shared_ptr<Texture> Process(const Camera& camera, Renderer& renderer, FullscreenQuad& quad,
			const std::shared_ptr<Texture>& depth, const std::shared_ptr<Texture>& normals);

		/**
		 * Keep the lit scene for the next frame.
		 * @param color GL_RGB16F, with the size of this effect
		 */
		void StoreFrame(const Texture& color, const Camera& camera);

		/**
		 * Call this when a frame was not stored, or the next one would reflect an old picture.
		 */
		void ForgetFrame() { m_HasLastFrame = false; }

		void OnResize(int width, int height);

		// Settings
		void SetStepCount(int count) { m_StepCount = glm::clamp(count, 1, 256); }
		void SetMaxDistance(float distance) { m_MaxDistance = glm::max(distance, 0.1f); }
		void SetThickness(float thickness) { m_Thickness = glm::max(thickness, 0.001f); }

		int GetStepCount() const { return m_StepCount; }
		float GetMaxDistance() const { return m_MaxDistance; }
		float GetThickness() const { return m_Thickness; }

		/**
		 * The texture Process() returned last (for debug views).
		 */
		std::shared_ptr<Texture> GetTexture() const { return m_Texture; }

		bool IsValid() const { return m_IsValid; }

	private:
		bool CreateFramebuffer(int width, int height);

		std::shared_ptr<Shader> m_Shader;
		std::shared_ptr<Framebuffer> m_Framebuffer;
		std::shared_ptr<Texture> m_Texture;

		// The last frame
		std::shared_ptr<Texture> m_LastColor;
		glm::mat4 m_LastViewProjection = glm::mat4(1.0f);
		bool m_HasLastFrame = false;

		int m_StepCount = 64;
		float m_MaxDistance = 15.0f;  // World units
		float m_Thickness = 0.3f;     // World units

		bool m_IsValid = false;
	};
}
