// VizEngine/src/VizEngine/Renderer/Skybox.h
// Chapter 31: Skybox Rendering — cubemap skybox that follows camera rotation (no translation).
// Chapter 58b: Render gets the cubemap, so one skybox can draw any sky.

#pragma once

#include <memory>
#include "VizEngine/Core.h"

namespace VizEngine
{
	class Texture;
	class Shader;
	class VertexArray;
	class VertexBuffer;
	class Camera;

	/**
	 * Skybox renderer using cubemap textures.
	 * Renders an environment cube that follows camera rotation but not translation.
	 */
	class VizEngine_API Skybox
	{
	public:
		Skybox();
		~Skybox() = default;

		/**
		 * Render the skybox.
		 * Call this after rendering the opaque scene. It sets and restores the depth state itself.
		 * @param camera Camera for view/projection matrices
		 * @param cubemap Cubemap texture (must be GL_TEXTURE_CUBE_MAP)
		 */
		void Render(const Camera& camera, const Texture& cubemap);

	private:
		std::unique_ptr<VertexArray> m_VAO;
		std::unique_ptr<VertexBuffer> m_VBO;
		std::shared_ptr<Shader> m_Shader;

		void SetupMesh();
	};
}
