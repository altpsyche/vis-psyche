// VizEngine/src/VizEngine/OpenGL/Texture.cpp

#include "Texture.h"
#include "ErrorHandling.h"
#include "VizEngine/Log.h"
#include "VizEngine/Core/Files.h"
#include "VizEngine/Core/Paths.h"
#include "stb_image.h"

#include <algorithm>
#include <bit>
#include <utility>

namespace VizEngine
{
    // Chapter 73d: stb_image cannot look into a pack, so it gets the bytes of the file
    static unsigned char* Decode(const std::filesystem::path& file, int& width, int& height, int& channels)
    {
        const std::string data = Files::Read(file).value_or("");
        return stbi_load_from_memory(reinterpret_cast<const unsigned char*>(data.data()), static_cast<int>(data.size()), &width, &height, &channels, 4);
    }

    Texture::Texture(const std::string& path)
        : m_texture(0), m_FilePath(path),
          m_Width(0), m_Height(0), m_BPP(0)
    {
        const std::filesystem::path file = Paths::Resolve(path);  // Chapter 55

        // Flip texture vertically (OpenGL expects bottom-left origin)
        stbi_set_flip_vertically_on_load_thread(1);
        
        // Load image (force 4 channels - RGBA)
        unsigned char* pixels = Decode(file, m_Width, m_Height, m_BPP);

        // Reset it, or later glTF images would be flipped too. Only for this thread: others read images now (Chapter 72c)
        stbi_set_flip_vertically_on_load_thread(0);

        if (!pixels)
        {
            VP_CORE_ERROR("Failed to load texture: {} ({})", path, Paths::ToUtf8(file));
            return;
        }

        // Create texture
        glGenTextures(1, &m_texture);
        glBindTexture(GL_TEXTURE_2D, m_texture);

        // Set parameters
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY, 8.0f);

        // Upload to GPU
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, m_Width, m_Height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
        glGenerateMipmap(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, 0);

        // The GPU has its own copy now
        stbi_image_free(pixels);

        SetName(path);
    }

    Texture::Texture(const unsigned char* data, int width, int height, int channels, TextureUse use)
        : m_texture(0), m_FilePath("embedded"),
          m_Width(width), m_Height(height), m_BPP(channels)
    {
        if (!data || width <= 0 || height <= 0 || channels <= 0)
        {
            VP_CORE_ERROR("Failed to create texture from raw data: invalid parameters");
            return;
        }

        glGenTextures(1, &m_texture);
        glBindTexture(GL_TEXTURE_2D, m_texture);

        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY, 8.0f);

        // Determine format based on channels. OpenGL knows sRGB only for three or four of them
        const bool isColor = use == TextureUse::Color;
        GLenum internalFormat = isColor ? GL_SRGB8_ALPHA8 : GL_RGBA8;
        GLenum dataFormat = GL_RGBA;

        if (channels == 3)
        {
            internalFormat = isColor ? GL_SRGB8 : GL_RGB8;
            dataFormat = GL_RGB;
        }
        else if (channels == 2)
        {
            internalFormat = GL_RG8;
            dataFormat = GL_RG;
        }
        else if (channels == 1)
        {
            internalFormat = GL_R8;
            dataFormat = GL_RED;
        }
        else if (channels != 4)
        {
            VP_CORE_WARN("Unsupported channel count: {}, defaulting to RGBA", channels);
        }

        // OpenGL expects every row to start at a multiple of 4 bytes, but our rows have no padding.
        // With 1 to 3 channels that skews the image, so read tightly packed rows, then restore the default
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        // The number of levels is fixed from the beginning. Only such a texture can have a second view (Chapter 70c)
        const int levels = static_cast<int>(std::bit_width(static_cast<unsigned int>(std::max(m_Width, m_Height))));
        glTexStorage2D(GL_TEXTURE_2D, levels, internalFormat, m_Width, m_Height);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, m_Width, m_Height, dataFormat, GL_UNSIGNED_BYTE, data);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        glGenerateMipmap(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, 0);
        m_PictureFormat = internalFormat == GL_SRGB8_ALPHA8 ? GL_RGBA8 : internalFormat == GL_SRGB8 ? GL_RGB8 : 0;
    }

    unsigned int Texture::GetPictureID() const
    {
        if (m_PictureFormat == 0) return m_texture;
        if (m_Picture == 0)
        {
            const int levels = static_cast<int>(std::bit_width(static_cast<unsigned int>(std::max(m_Width, m_Height))));
            glGenTextures(1, &m_Picture);
            glTextureView(m_Picture, GL_TEXTURE_2D, m_texture, m_PictureFormat, 0, levels, 0, 1);
            glTextureParameteri(m_Picture, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        }
        return m_Picture;
    }

    std::vector<unsigned char> Texture::ReadPixels() const
    {
        std::vector<unsigned char> pixels(static_cast<size_t>(m_Width) * m_Height * 4);
        glGetTextureImage(m_texture, 0, GL_RGBA, GL_UNSIGNED_BYTE, static_cast<GLsizei>(pixels.size()), pixels.data());
        return pixels;
    }

    Texture::Texture(int width, int height, unsigned int internalFormat, unsigned int format, unsigned int dataType)
        : m_texture(0), m_FilePath("framebuffer"),
          m_Width(width), m_Height(height), m_BPP(4)
    {
        glGenTextures(1, &m_texture);
        glBindTexture(GL_TEXTURE_2D, m_texture);

        // Allocate texture storage (data = nullptr for empty texture)
        glTexImage2D(
            GL_TEXTURE_2D,
            0,                    // mipmap level
            internalFormat,       // e.g., GL_RGBA8 or GL_DEPTH_COMPONENT24
            m_Width,
            m_Height,
            0,                    // border (must be 0)
            format,               // e.g., GL_RGBA or GL_DEPTH_COMPONENT
            dataType,             // e.g., GL_UNSIGNED_BYTE or GL_FLOAT
            nullptr               // no pixel data (allocate empty)
        );

        // Set texture parameters suitable for framebuffer attachments
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

        glBindTexture(GL_TEXTURE_2D, 0);

        VP_CORE_INFO("Empty texture created: ID={}, Size={}x{}", m_texture, m_Width, m_Height);
    }

    std::shared_ptr<Texture> Texture::LoadFile(const std::string& path, TextureUse use)
    {
        const std::filesystem::path file = Paths::Resolve(path);
        int width = 0, height = 0, channels = 0;
        unsigned char* pixels = Decode(file, width, height, channels);
        if (!pixels)
        {
            VP_CORE_ERROR("Failed to load texture: {} ({})", path, Paths::ToUtf8(file));
            return nullptr;
        }

        auto texture = std::make_shared<Texture>(pixels, width, height, 4, use);
        stbi_image_free(pixels);
        texture->SetName(path);
        return texture;
    }

    std::shared_ptr<Texture> Texture::LoadHDR(const std::string& filepath)
    {
        int width = 0, height = 0, channels = 0;
        const std::filesystem::path file = Paths::Resolve(filepath);  // Chapter 55
        const std::string bytes = Files::Read(file).value_or("");

        // stb_image loads the top row first, OpenGL expects the bottom row first
        stbi_set_flip_vertically_on_load_thread(1);
        float* data = stbi_loadf_from_memory(reinterpret_cast<const unsigned char*>(bytes.data()), static_cast<int>(bytes.size()), &width, &height, &channels, 3);  // Floating-point data, always RGB
        stbi_set_flip_vertically_on_load_thread(0);

        if (!data)
        {
            VP_CORE_ERROR("Failed to load HDR texture: {} ({})", filepath, Paths::ToUtf8(file));
            return nullptr;
        }

        // An empty 16-bit float texture, linear filtering, clamped at the edges (Chapter 27)
        auto texture = std::make_shared<Texture>(width, height, GL_RGB16F, GL_RGB, GL_FLOAT);
        texture->m_FilePath = filepath;
        texture->SetName(filepath);
        texture->m_BPP = channels;
        texture->m_IsHDR = true;

        // Fill it with the image
        glBindTexture(GL_TEXTURE_2D, texture->m_texture);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width, height, GL_RGB, GL_FLOAT, data);
        glBindTexture(GL_TEXTURE_2D, 0);
        stbi_image_free(data);

        VP_CORE_INFO("HDR Texture loaded: {} ({}x{}, {} channels)", filepath, width, height, channels);
        return texture;
    }

    Texture::Texture(int resolution, bool isHDR)
        : m_texture(0), m_FilePath("cubemap"),
          m_Width(resolution), m_Height(resolution), m_BPP(3),
          m_IsCubemap(true), m_IsHDR(isHDR)
    {
        glGenTextures(1, &m_texture);
        glBindTexture(GL_TEXTURE_CUBE_MAP, m_texture);

        // Allocate storage for all 6 faces
        GLenum internalFormat = isHDR ? GL_RGB16F : GL_RGB8;
        GLenum format = GL_RGB;
        GLenum type = isHDR ? GL_FLOAT : GL_UNSIGNED_BYTE;

        for (unsigned int i = 0; i < 6; ++i)
        {
            glTexImage2D(
                GL_TEXTURE_CUBE_MAP_POSITIVE_X + i,  // Face target
                0,                                    // Mipmap level
                internalFormat,
                m_Width,
                m_Height,
                0,                                    // Border
                format,
                type,
                nullptr                               // No data (allocate empty)
            );
        }

        // Set texture parameters
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);

        glBindTexture(GL_TEXTURE_CUBE_MAP, 0);

        VP_CORE_INFO("Empty cubemap created: {}x{} per face ({})",
            m_Width, m_Height, isHDR ? "HDR" : "LDR");
    }

    Texture::~Texture()
    {
        if (m_texture != 0)
        {
            glDeleteTextures(1, &m_texture);
        }
        if (m_Picture != 0)
            glDeleteTextures(1, &m_Picture);
    }

    Texture::Texture(Texture&& other) noexcept
        : m_texture(other.m_texture)
        , m_Picture(std::exchange(other.m_Picture, 0))
        , m_PictureFormat(other.m_PictureFormat)
        , m_FilePath(std::move(other.m_FilePath))
        , m_Width(other.m_Width)
        , m_Height(other.m_Height)
        , m_BPP(other.m_BPP)
        , m_IsCubemap(other.m_IsCubemap)
        , m_IsHDR(other.m_IsHDR)
    {
        other.m_texture = 0;
        other.m_IsCubemap = false;
        other.m_IsHDR = false;
    }

    Texture& Texture::operator=(Texture&& other) noexcept
    {
        if (this != &other)
        {
            if (m_texture != 0)
                glDeleteTextures(1, &m_texture);
            if (m_Picture != 0)
                glDeleteTextures(1, &m_Picture);

            m_Picture = std::exchange(other.m_Picture, 0);
            m_PictureFormat = other.m_PictureFormat;
            m_texture = other.m_texture;
            m_FilePath = std::move(other.m_FilePath);
            m_Width = other.m_Width;
            m_Height = other.m_Height;
            m_BPP = other.m_BPP;
            m_IsCubemap = other.m_IsCubemap;
            m_IsHDR = other.m_IsHDR;

            other.m_texture = 0;
            other.m_IsCubemap = false;
            other.m_IsHDR = false;
        }
        return *this;
    }

    void Texture::SetName(const std::string& name)
    {
        ErrorHandling::SetLabel(GL_TEXTURE, m_texture, name);
    }

    void Texture::Bind(unsigned int slot) const
    {
        glActiveTexture(GL_TEXTURE0 + slot);

        if (m_IsCubemap)
            glBindTexture(GL_TEXTURE_CUBE_MAP, m_texture);
        else
            glBindTexture(GL_TEXTURE_2D, m_texture);
    }

    void Texture::Unbind() const
    {
        if (m_IsCubemap)
            glBindTexture(GL_TEXTURE_CUBE_MAP, 0);
        else
            glBindTexture(GL_TEXTURE_2D, 0);
    }

    void Texture::SetFilter(unsigned int minFilter, unsigned int magFilter)
    {
        GLenum target = m_IsCubemap ? GL_TEXTURE_CUBE_MAP : GL_TEXTURE_2D;
        glBindTexture(target, m_texture);
        glTexParameteri(target, GL_TEXTURE_MIN_FILTER, minFilter);
        glTexParameteri(target, GL_TEXTURE_MAG_FILTER, magFilter);
        glBindTexture(target, 0);
    }

    void Texture::SetWrap(unsigned int sWrap, unsigned int tWrap)
    {
        GLenum target = m_IsCubemap ? GL_TEXTURE_CUBE_MAP : GL_TEXTURE_2D;
        glBindTexture(target, m_texture);
        glTexParameteri(target, GL_TEXTURE_WRAP_S, sWrap);
        glTexParameteri(target, GL_TEXTURE_WRAP_T, tWrap);
        glBindTexture(target, 0);
    }

    void Texture::SetBorderColor(const float color[4])
    {
        GLenum target = m_IsCubemap ? GL_TEXTURE_CUBE_MAP : GL_TEXTURE_2D;
        glBindTexture(target, m_texture);
        glTexParameterfv(target, GL_TEXTURE_BORDER_COLOR, color);
        glBindTexture(target, 0);
    }

}  // namespace VizEngine
