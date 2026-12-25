// VizEngine/src/VizEngine/OpenGL/Texture.h
// Chapter 11: Textures — 2D texture loading from a file.
// Chapter 20: Model Loader Materials — constructor for raw pixel data added.
// Chapter 27: Framebuffers — empty texture constructor for attachments added.
// Chapter 28: Texture Parameters — SetFilter, SetWrap and SetBorderColor added, anisotropic filtering turned on.
// Chapter 30: Cubemaps and HDR — LoadHDR and empty cubemap constructor added.
// Chapter 54: Debug and Release Builds — SetName added.
// Chapter 55: Projects and Paths — paths begin with resources/ or assets/.

#pragma once

#include <memory>
#include <string>
#include <glad/glad.h>
#include "VizEngine/Core.h"

namespace VizEngine
{
	class VizEngine_API Texture
	{
	public:
		// Load from file
		Texture(const std::string& path);
		
		// Create from raw pixel data (for embedded textures in glTF)
		Texture(const unsigned char* data, int width, int height, int channels = 4);
	
	/**
	 * Create an empty texture for use as a framebuffer attachment.
	 * @param width Texture width
	 * @param height Texture height
	 * @param internalFormat OpenGL internal format (e.g., GL_RGBA8, GL_DEPTH_COMPONENT24)
	 * @param format OpenGL format (e.g., GL_RGBA, GL_DEPTH_COMPONENT)
	 * @param dataType Data type (e.g., GL_UNSIGNED_BYTE, GL_FLOAT)
	 */
	Texture(int width, int height, unsigned int internalFormat, unsigned int format, unsigned int dataType);

	/**
	 * Load an HDR image, such as an equirectangular environment map (GL_RGB16F).
	 * Unlike Texture(path): floating-point values, no mipmaps, clamped at the edges.
	 * @param filepath Path to .hdr file
	 * @return The texture, or nullptr if the file cannot be loaded
	 */
	static std::shared_ptr<Texture> LoadHDR(const std::string& filepath);

	/**
	 * Create an empty cubemap texture.
	 * @param resolution Resolution per face (e.g., 512, 1024)
	 * @param isHDR Use HDR format (GL_RGB16F) or LDR (GL_RGB8)
	 */
	Texture(int resolution, bool isHDR);
		
		~Texture();

		// Prevent copying (Rule of 5)
		Texture(const Texture&) = delete;
		Texture& operator=(const Texture&) = delete;

		// Allow moving
		Texture(Texture&& other) noexcept;
		Texture& operator=(Texture&& other) noexcept;

		void Bind(unsigned int slot = 0) const;
		void Unbind() const;

		/**
		 * The name that tools such as RenderDoc show (Chapter 54). A file gives its path as the name.
		 */
		void SetName(const std::string& name);

		// Configuration
		void SetFilter(unsigned int minFilter, unsigned int magFilter);
		void SetWrap(unsigned int sWrap, unsigned int tWrap);
		void SetBorderColor(const float color[4]);

		inline int GetWidth() const { return m_Width; }
		inline int GetHeight() const { return m_Height; }
		inline unsigned int GetID() const { return m_texture; }
		inline bool IsCubemap() const { return m_IsCubemap; }
	inline bool IsHDR() const { return m_IsHDR; }

	private:
		unsigned int m_texture;
		std::string m_FilePath;
		int m_Width, m_Height, m_BPP;
		bool m_IsCubemap = false;
		bool m_IsHDR = false;
	};
}