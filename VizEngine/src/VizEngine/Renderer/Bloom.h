// VizEngine/src/VizEngine/Renderer/Bloom.h
// Chapter 40: Bloom — multi-pass bloom: brightness extraction + ping-pong Gaussian blur.
// Chapter 67: Draws into the textures of a view.

#pragma once

#include "VizEngine/Core.h"
#include <memory>

namespace VizEngine
{
    class Framebuffer;
    class Shader;
    class Texture;
    class FullscreenQuad;

    /**
     * What each view has of its own (Chapter 67).
     */
    struct VizEngine_API BloomTargets
    {
        std::shared_ptr<Texture> Extract;
        std::shared_ptr<Texture> Blur1;  // Ping-pong buffer 1
        std::shared_ptr<Texture> Blur2;  // Ping-pong buffer 2
        std::shared_ptr<Framebuffer> ExtractFB;
        std::shared_ptr<Framebuffer> BlurFB1;
        std::shared_ptr<Framebuffer> BlurFB2;
        bool IsComplete = false;

        // Makes the textures, if there are none of this size yet
        void Resize(int width, int height);
    };

    /**
     * Bloom post-processing effect.
     * Extracts bright regions, applies Gaussian blur, returns bloom texture.
     */
    class VizEngine_API Bloom
    {
    public:
        Bloom();
        ~Bloom() = default;

        /**
         * Process HDR texture to generate bloom.
         * @param targets Of the view (Chapter 67)
         * @param hdrTexture Input HDR framebuffer color attachment
         * @return Bloom texture with half the size of the input, or null on failure
         */
        std::shared_ptr<Texture> Process(BloomTargets& targets, std::shared_ptr<Texture> hdrTexture);

        // Settings
        void SetThreshold(float threshold) { m_Threshold = threshold; }
        void SetKnee(float knee) { m_Knee = knee; }
        void SetBlurPasses(int passes) { m_BlurPasses = passes; }

        float GetThreshold() const { return m_Threshold; }
        float GetKnee() const { return m_Knee; }
        int GetBlurPasses() const { return m_BlurPasses; }

        // Validation
        bool IsValid() const { return m_IsValid; }

    private:
        // Shaders
        std::shared_ptr<Shader> m_ExtractShader;
        std::shared_ptr<Shader> m_BlurShader;

        // Fullscreen quad for rendering
        std::shared_ptr<FullscreenQuad> m_Quad;

        // Bloom parameters
        float m_Threshold = 1.0f;    // Brightness threshold for bloom
        float m_Knee = 0.1f;         // Soft threshold range
        int m_BlurPasses = 5;        // Number of blur iterations (more = softer)

        // Validation flag
        bool m_IsValid = false;
    };
}
