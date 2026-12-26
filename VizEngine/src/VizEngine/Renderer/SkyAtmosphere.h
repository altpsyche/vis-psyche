// VizEngine/src/VizEngine/Renderer/SkyAtmosphere.h
// Chapter 58c: Sky and Atmosphere — a sky that is computed from the direction of the sun.

#pragma once

#include "VizEngine/Core.h"
#include "VizEngine/Core/Components.h"
#include "glm.hpp"
#include <memory>

namespace VizEngine
{
	class Camera;
	class Framebuffer;
	class FullscreenQuad;
	class Mesh;
	class Renderer;
	class Shader;
	class Texture;

	/**
	 * Computes the sky of an Atmosphere component, and the light that comes from it.
	 *
	 * The work is done in tables, which are small textures. They change only when the sun or the
	 * component changes. After that, a pixel of the sky costs only one look into a table.
	 */
	class VizEngine_API SkyAtmosphere
	{
	public:
		SkyAtmosphere();
		~SkyAtmosphere() = default;

		/**
		 * What is left of sunlight of 1 when it arrives at the ground. Needs no OpenGL.
		 * @param toSun Direction towards the sun, with a length of 1
		 */
		static glm::vec3 GetSunlight(const Atmosphere& atmosphere, const glm::vec3& toSun);

		/**
		 * Compute everything again, if something has changed since the last call.
		 * @param toSun Direction towards the sun, with a length of 1
		 * @param sunColor Light of the sun above the air
		 */
		void Update(const Atmosphere& atmosphere, const glm::vec3& toSun, const glm::vec3& sunColor,
			Renderer& renderer, FullscreenQuad& quad);

		/**
		 * Draw the sky and the disk of the sun where no object is.
		 */
		void Render(const Camera& camera, Renderer& renderer, FullscreenQuad& quad);

		/**
		 * The computed sky for image-based lighting. Always the same object, Update() writes into its textures.
		 */
		const std::shared_ptr<Sky>& GetSky() const { return m_Sky; }

		bool IsValid() const { return m_IsValid; }

	private:
		bool CreateTextures();

		// Draw a shader into one mip level of all six faces
		void DrawFaces(Shader& shader, const Texture& cubemap, int level);

		std::shared_ptr<Shader> m_TransmittanceShader;
		std::shared_ptr<Shader> m_ManyShader;
		std::shared_ptr<Shader> m_SkyShader;
		std::shared_ptr<Shader> m_CubemapShader;
		std::shared_ptr<Shader> m_IrradianceShader;
		std::shared_ptr<Shader> m_PrefilterShader;
		std::shared_ptr<Shader> m_ScreenShader;

		// The three tables, see atmosphere.glsl
		std::shared_ptr<Texture> m_Transmittance;
		std::shared_ptr<Texture> m_Many;
		std::shared_ptr<Texture> m_SkyTable;
		std::shared_ptr<Framebuffer> m_TransmittanceFramebuffer;
		std::shared_ptr<Framebuffer> m_ManyFramebuffer;
		std::shared_ptr<Framebuffer> m_SkyFramebuffer;

		std::shared_ptr<Framebuffer> m_CubemapFramebuffer;
		std::shared_ptr<Mesh> m_Cube;
		std::shared_ptr<Sky> m_Sky;

		// What the textures were made from
		Atmosphere m_LastAtmosphere;
		glm::vec3 m_LastToSun = glm::vec3(0.0f);
		glm::vec3 m_LastSunColor = glm::vec3(0.0f);
		int m_LastShaderCount = 0;  // 0: never

		bool m_IsValid = false;
	};
}
