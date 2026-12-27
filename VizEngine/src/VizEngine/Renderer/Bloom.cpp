// VizEngine/src/VizEngine/Renderer/Bloom.cpp

#include "Bloom.h"
#include "VizEngine/OpenGL/Framebuffer.h"
#include "VizEngine/OpenGL/Shader.h"
#include "VizEngine/OpenGL/Texture.h"
#include "VizEngine/OpenGL/FullscreenQuad.h"
#include "VizEngine/Log.h"

#include <glad/glad.h>
#include <algorithm>
#include <exception>

namespace VizEngine
{
    Bloom::Bloom()
    {
        // ====================================================================
        // Load Shaders (the Shader constructor throws on failure)
        // ====================================================================
        try
        {
            m_ExtractShader = std::make_shared<Shader>("resources/shaders/bloom_extract.shader");
            m_BlurShader = std::make_shared<Shader>("resources/shaders/bloom_blur.shader");
        }
        catch (const std::exception& e)
        {
            VP_CORE_ERROR("Bloom: Failed to load shaders: {}", e.what());
            m_IsValid = false;
            return;
        }

        // ====================================================================
        // Create Fullscreen Quad
        // ====================================================================
        m_Quad = std::make_shared<FullscreenQuad>();

        // All validations passed - mark as valid
        m_IsValid = true;

        VP_CORE_INFO("Bloom created: {} blur passes", m_BlurPasses);
    }

    void BloomTargets::Resize(int width, int height)
    {
        if (Extract && Extract->GetWidth() == width && Extract->GetHeight() == height) return;

        // ====================================================================
        // Create Textures (RGB16F for HDR bloom)
        // ====================================================================
        Extract = std::make_shared<Texture>(
            width, height, GL_RGB16F, GL_RGB, GL_FLOAT
        );
        Blur1 = std::make_shared<Texture>(
            width, height, GL_RGB16F, GL_RGB, GL_FLOAT
        );
        Blur2 = std::make_shared<Texture>(
            width, height, GL_RGB16F, GL_RGB, GL_FLOAT
        );

        // ====================================================================
        // Create Framebuffers
        // ====================================================================
        ExtractFB = std::make_shared<Framebuffer>(width, height);
        ExtractFB->AttachColorTexture(Extract, 0);
        
        BlurFB1 = std::make_shared<Framebuffer>(width, height);
        BlurFB1->AttachColorTexture(Blur1, 0);
        
        BlurFB2 = std::make_shared<Framebuffer>(width, height);
        BlurFB2->AttachColorTexture(Blur2, 0);
        Extract->SetName("Bloom extract");
        ExtractFB->SetName("Bloom extract");
        Blur1->SetName("Bloom blur 1");
        BlurFB1->SetName("Bloom blur 1");
        Blur2->SetName("Bloom blur 2");
        BlurFB2->SetName("Bloom blur 2");

        // Verify framebuffers are complete
        IsComplete = ExtractFB->IsComplete() && BlurFB1->IsComplete() && BlurFB2->IsComplete();
        if (!IsComplete)
            VP_CORE_ERROR("Bloom: Framebuffers not complete!");
    }

    std::shared_ptr<Texture> Bloom::Process(BloomTargets& targets, std::shared_ptr<Texture> hdrTexture)
    {
        // Early return if shaders failed to load
        if (!m_IsValid)
        {
            VP_CORE_ERROR("Bloom::Process called on invalid Bloom instance");
            return hdrTexture;  // Return input unchanged
        }

        VP_CORE_ASSERT(hdrTexture, "Bloom needs a picture");

        // Half resolution, clamped to at least 1
        targets.Resize(std::max(hdrTexture->GetWidth() / 2, 1), std::max(hdrTexture->GetHeight() / 2, 1));
        if (!targets.IsComplete) return nullptr;

        // ====================================================================
        // Save and disable depth test (post-processing operates in 2D)
        // ====================================================================
        GLboolean depthTestEnabled;
        glGetBooleanv(GL_DEPTH_TEST, &depthTestEnabled);
        glDisable(GL_DEPTH_TEST);

        // ====================================================================
        // Pass 1: Extract Bright Regions
        // ====================================================================
        targets.ExtractFB->Bind();
        glClear(GL_COLOR_BUFFER_BIT);

        m_ExtractShader->Bind();
        m_ExtractShader->SetInt("u_HDRBuffer", 0);
        m_ExtractShader->SetFloat("u_Threshold", m_Threshold);
        m_ExtractShader->SetFloat("u_Knee", m_Knee);

        hdrTexture->Bind(0);
        m_Quad->Render();

        targets.ExtractFB->Unbind();

        // ====================================================================
        // Pass 2: Blur (Ping-Pong between two framebuffers)
        // ====================================================================
        m_BlurShader->Bind();
        m_BlurShader->SetVec2("u_TextureSize", glm::vec2(targets.Extract->GetWidth(), targets.Extract->GetHeight()));

        std::shared_ptr<Texture> sourceTexture = targets.Extract;

        for (int i = 0; i < m_BlurPasses; ++i)
        {
            // Ping-pong between buffer pairs to avoid read/write conflicts:
            // - If source is Blur1, write horizontal to Blur2, vertical to Blur1
            // - Otherwise (Extract or Blur2), write horizontal to Blur1, vertical to Blur2
            bool sourceIsBlur1 = (sourceTexture == targets.Blur1);
            
            std::shared_ptr<Framebuffer> intermediateFB = sourceIsBlur1 ? targets.BlurFB2 : targets.BlurFB1;
            std::shared_ptr<Texture> intermediateTex = sourceIsBlur1 ? targets.Blur2 : targets.Blur1;
            std::shared_ptr<Framebuffer> finalFB = sourceIsBlur1 ? targets.BlurFB1 : targets.BlurFB2;
            std::shared_ptr<Texture> finalTex = sourceIsBlur1 ? targets.Blur1 : targets.Blur2;

            // Horizontal pass: read from sourceTexture, write to intermediateFB
            intermediateFB->Bind();
            glClear(GL_COLOR_BUFFER_BIT);
            m_BlurShader->SetBool("u_Horizontal", true);
            m_BlurShader->SetInt("u_Image", 0);
            sourceTexture->Bind(0);
            m_Quad->Render();
            intermediateFB->Unbind();

            // Vertical pass: read from intermediateTex, write to finalFB
            finalFB->Bind();
            glClear(GL_COLOR_BUFFER_BIT);
            m_BlurShader->SetBool("u_Horizontal", false);
            m_BlurShader->SetInt("u_Image", 0);
            intermediateTex->Bind(0);
            m_Quad->Render();
            finalFB->Unbind();

            // Update source for next iteration
            sourceTexture = finalTex;
        }

        // ====================================================================
        // Restore depth test state
        // ====================================================================
        if (depthTestEnabled)
            glEnable(GL_DEPTH_TEST);

        // Return final blurred result
        return sourceTexture;
    }
}
