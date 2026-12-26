// VizEngine/src/VizEngine/Renderer/Sky.h
// Chapter 58b: Environment — a sky and the light that comes from it.

#pragma once

#include "VizEngine/Core.h"
#include <memory>

namespace VizEngine
{
	class Texture;

	/**
	 * The background of a scene, and the two maps for image-based lighting that are made from it (Chapter 38).
	 * Many scenes can share one sky, so nothing changes it after the constructor.
	 */
	class VizEngine_API Sky
	{
	public:
		/**
		 * Computes both maps, which is too slow to do it every frame.
		 * @param cubemap Where it comes from does not matter: a photo, or a color
		 */
		explicit Sky(std::shared_ptr<Texture> cubemap);

		const std::shared_ptr<Texture>& GetCubemap() const { return m_Cubemap; }

		// nullptr if a shader is missing. Then the sky is visible, but gives no light
		const std::shared_ptr<Texture>& GetIrradianceMap() const { return m_IrradianceMap; }
		const std::shared_ptr<Texture>& GetPrefilteredMap() const { return m_PrefilteredMap; }

	private:
		std::shared_ptr<Texture> m_Cubemap;
		std::shared_ptr<Texture> m_IrradianceMap;   // Diffuse light
		std::shared_ptr<Texture> m_PrefilteredMap;  // Reflections, one mip level per roughness
	};
}
