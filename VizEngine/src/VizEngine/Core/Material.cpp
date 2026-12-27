// VizEngine/src/VizEngine/Core/Material.cpp

#include "VizEngine/Core/Material.h"
#include "VizEngine/OpenGL/Commons.h"
#include "VizEngine/OpenGL/Shader.h"

namespace VizEngine
{
    void Material::BindAlpha(Shader& shader) const
    {
        shader.SetFloat("u_Alpha", BaseColor.a);
        shader.SetFloat("u_AlphaCutoff", GetCutoff());
        shader.SetBool("u_UseAlbedoTexture", BaseColorTexture != nullptr);
        if (BaseColorTexture)
            BaseColorTexture->Bind(TextureSlots::Albedo);
    }
}
