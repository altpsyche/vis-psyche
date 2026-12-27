// VizEngine/src/VizEngine/Renderer/SSAOEffect.h
// Chapter 48: Screen-space ambient occlusion from the depth and normals of the opaque objects.
// Chapter 67: Draws into the textures of a view.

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
	 * What each view has of its own (Chapter 67).
	 */
	struct VizEngine_API SSAOTargets
	{
		std::shared_ptr<Texture> Raw;
		std::shared_ptr<Texture> Blurred;
		std::shared_ptr<Framebuffer> RawFramebuffer;
		std::shared_ptr<Framebuffer> BlurFramebuffer;
		bool IsComplete = false;

		// Makes the textures, if there are none of this size yet
		void Resize(int width, int height);
	};

	/**
	 * Estimates how much ambient light reaches each pixel.
	 *
	 * The result is not an image to blend over the scene. The lighting shaders read it and
	 * multiply only their ambient term with it, so it must be ready before the lighting starts.
	 */
	class VizEngine_API SSAOEffect
	{
	public:
		// Must match MAX_SAMPLES in ssao.shader
		static constexpr int MaxSamples = 64;

		SSAOEffect();
		~SSAOEffect() = default;

		/**
		 * @param targets Of the view (Chapter 67)
		 * @param depth Finished depth of the opaque objects
		 * @param normals World-space normals, alpha 0 for the background
		 * @return One channel, 1 = open and 0 = occluded, or null on failure. Belongs to the view
		 */
		std::shared_ptr<Texture> Process(SSAOTargets& targets, const Camera& camera, Renderer& renderer, FullscreenQuad& quad,
			const std::shared_ptr<Texture>& depth, const std::shared_ptr<Texture>& normals);

		// Settings
		void SetRadius(float radius) { m_Radius = glm::max(radius, 0.01f); }
		void SetBias(float bias) { m_Bias = glm::max(bias, 0.0f); }
		void SetPower(float power) { m_Power = glm::max(power, 0.0f); }
		void SetSampleCount(int count);
		void SetEnableBlur(bool enable) { m_EnableBlur = enable; }

		float GetRadius() const { return m_Radius; }
		float GetBias() const { return m_Bias; }
		float GetPower() const { return m_Power; }
		int GetSampleCount() const { return m_SampleCount; }
		bool GetEnableBlur() const { return m_EnableBlur; }

		/**
		 * The texture Process() returned last for this view (for debug views).
		 */
		std::shared_ptr<Texture> GetTexture(const SSAOTargets& targets) const { return m_EnableBlur ? targets.Blurred : targets.Raw; }

		bool IsValid() const { return m_IsValid; }

	private:
		/**
		 * Compute the sample points and send them to the shader.
		 */
		void UploadSamples();

		std::shared_ptr<Shader> m_Shader;
		std::shared_ptr<Shader> m_BlurShader;

		float m_Radius = 1.0f;    // World units
		float m_Bias = 0.02f;     // World units
		float m_Power = 1.5f;     // Above 1 makes the occlusion stronger
		int m_SampleCount = 16;
		bool m_EnableBlur = true;

		bool m_IsValid = false;
	};
}
