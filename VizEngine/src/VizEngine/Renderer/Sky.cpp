// VizEngine/src/VizEngine/Renderer/Sky.cpp

#include "Sky.h"
#include "VizEngine/Log.h"
#include "VizEngine/OpenGL/CubemapUtils.h"
#include "VizEngine/OpenGL/Texture.h"

namespace VizEngine
{
	Sky::Sky(std::shared_ptr<Texture> cubemap)
		: m_Cubemap(std::move(cubemap))
	{
		VP_CORE_ASSERT(m_Cubemap && m_Cubemap->IsCubemap(), "A sky needs a cubemap");

		m_IrradianceMap = CubemapUtils::GenerateIrradianceMap(m_Cubemap, 32);
		m_PrefilteredMap = CubemapUtils::GeneratePrefilteredMap(m_Cubemap, 512);
	}
}
