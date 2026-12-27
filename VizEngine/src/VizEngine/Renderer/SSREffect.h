// VizEngine/src/VizEngine/Renderer/SSREffect.h
// Chapter 49: Screen-space reflections from the depth, the normals and the color of the last frame.
// Chapter 67: Draws into the textures of a view, which also keeps the last frame.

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
	 * What each view has of its own (Chapter 67). Written again in each frame.
	 */
	struct VizEngine_API SSRTargets
	{
		std::shared_ptr<Texture> Reflections;
		std::shared_ptr<Framebuffer> Target;
		bool IsComplete = false;

		// Makes the texture, if there is none of this size yet
		void Resize(int width, int height);
	};

	/**
	 * What a view remembers from one frame to the next (Chapter 67).
	 */
	struct SSRHistory
	{
		std::shared_ptr<Texture> Color;
		glm::mat4 ViewProjection = glm::mat4(1.0f);
		bool IsValid = false;  // False: forget the picture, or the next one would reflect an old one
	};

	/**
	 * Finds what each pixel would reflect if it were a mirror.
	 *
	 * The result replaces the reflection of the environment map in the lighting shaders, so it must
	 * be ready before the lighting starts. The color of this frame does not exist then, so
	 * we need a copy of the last one. It belongs to one camera, so each view has its own.
	 */
	class VizEngine_API SSREffect
	{
	public:
		SSREffect();
		~SSREffect() = default;

		/**
		 * @param depth Finished depth of the opaque objects
		 * @param normals World-space normals, alpha 0 for the background
		 * @return Color times confidence, and the confidence in alpha. The mipmaps hold blurred versions.
		 *         Null without a last frame or on failure. Belongs to the view
		 */
		std::shared_ptr<Texture> Process(SSRTargets& targets, const SSRHistory& last, const Camera& camera, Renderer& renderer, FullscreenQuad& quad,
			const std::shared_ptr<Texture>& depth, const std::shared_ptr<Texture>& normals);

		/**
		 * Keep the lit scene for the next frame.
		 * @param color GL_RGB16F
		 */
		void StoreFrame(SSRHistory& last, const Texture& color, const Camera& camera);

		// Settings
		void SetStepCount(int count) { m_StepCount = glm::clamp(count, 1, 256); }
		void SetMaxDistance(float distance) { m_MaxDistance = glm::max(distance, 0.1f); }
		void SetThickness(float thickness) { m_Thickness = glm::max(thickness, 0.001f); }

		int GetStepCount() const { return m_StepCount; }
		float GetMaxDistance() const { return m_MaxDistance; }
		float GetThickness() const { return m_Thickness; }

		bool IsValid() const { return m_IsValid; }

	private:
		std::shared_ptr<Shader> m_Shader;

		int m_StepCount = 64;
		float m_MaxDistance = 15.0f;  // World units
		float m_Thickness = 0.3f;     // World units

		bool m_IsValid = false;
	};
}
