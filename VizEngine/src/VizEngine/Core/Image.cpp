// VizEngine/src/VizEngine/Core/Image.cpp

#include "Image.h"
#include "VizEngine/Core/Files.h"
#include "VizEngine/Core/Paths.h"

#include "stb_image.h"
#include "stb_image_write.h"  // Comes with tinygltf

#include <algorithm>
#include <cmath>
#include <memory>

namespace VizEngine
{
	// Each new pixel is the average of all old ones that it covers. A single one of them would flicker
	template <typename T>
	static std::vector<float> Average(const T* pixels, glm::ivec2 from, glm::ivec2 to)
	{
		std::vector<float> result;
		result.reserve(4 * static_cast<size_t>(to.x) * to.y);
		for (int y = 0; y < to.y; y++)
		{
			const int top = static_cast<int>(static_cast<int64_t>(y) * from.y / to.y);
			const int bottom = static_cast<int>(static_cast<int64_t>(y + 1) * from.y / to.y);
			for (int x = 0; x < to.x; x++)
			{
				const int left = static_cast<int>(static_cast<int64_t>(x) * from.x / to.x);
				const int right = static_cast<int>(static_cast<int64_t>(x + 1) * from.x / to.x);
				glm::vec4 sum(0.0f);
				for (int row = top; row < bottom; row++)
				{
					const T* pixel = pixels + 4 * (static_cast<size_t>(row) * from.x + left);
					for (int column = left; column < right; column++, pixel += 4)
						sum += glm::vec4(pixel[0], pixel[1], pixel[2], pixel[3]);
				}
				sum /= static_cast<float>((bottom - top) * (right - left));
				result.insert(result.end(), { sum.x, sum.y, sum.z, sum.w });
			}
		}
		return result;
	}

	static glm::ivec2 FitSize(glm::ivec2 size, int maxSize)
	{
		const int longest = std::max(size.x, size.y);
		if (maxSize <= 0 || longest <= maxSize) return size;
		return glm::max(glm::ivec2(1), glm::ivec2(glm::round(glm::vec2(size) * (static_cast<float>(maxSize) / longest))));
	}

	// The brightness of a sky can be anything, so half of the pixels become darker than a middle gray
	static void ShowHDR(std::vector<float>& pixels)
	{
		std::vector<float> lights;
		for (size_t i = 0; i < pixels.size(); i += 4)
			lights.push_back(glm::dot(glm::vec3(pixels[i], pixels[i + 1], pixels[i + 2]), glm::vec3(0.2126f, 0.7152f, 0.0722f)));
		const auto middle = lights.begin() + static_cast<std::ptrdiff_t>(lights.size() / 2);
		std::nth_element(lights.begin(), middle, lights.end());
		const float exposure = 0.3f / std::max(*middle, 0.0001f);
		for (size_t i = 0; i < pixels.size(); i++)
		{
			const float light = exposure * std::max(pixels[i], 0.0f);
			pixels[i] = i % 4 == 3 ? 255.0f : 255.0f * std::pow(light / (1.0f + light), 1.0f / 2.2f);  // Reinhard (Chapter 39)
		}
	}

	static std::vector<unsigned char> ToBytes(const std::vector<float>& pixels)
	{
		std::vector<unsigned char> bytes(pixels.size());
		std::transform(pixels.begin(), pixels.end(), bytes.begin(), [](float value) { return static_cast<unsigned char>(value + 0.5f); });
		return bytes;
	}

	Image Image::Read(const std::filesystem::path& file, int maxSize)
	{
		const std::string data = Files::Read(file).value_or("");  // Chapter 73d
		const auto* bytes = reinterpret_cast<const unsigned char*>(data.data());
		const int count = static_cast<int>(data.size());
		glm::ivec2 whole(0);
		int channels = 0;
		if (stbi_is_hdr_from_memory(bytes, count))
		{
			const std::unique_ptr<float, void (*)(void*)> pixels(stbi_loadf_from_memory(bytes, count, &whole.x, &whole.y, &channels, 4), stbi_image_free);
			if (!pixels) return {};
			const glm::ivec2 size = FitSize(whole, maxSize);
			std::vector<float> smaller = Average(pixels.get(), whole, size);
			ShowHDR(smaller);
			return { size.x, size.y, ToBytes(smaller) };
		}
		const std::unique_ptr<unsigned char, void (*)(void*)> pixels(stbi_load_from_memory(bytes, count, &whole.x, &whole.y, &channels, 4), stbi_image_free);
		if (!pixels) return {};
		const glm::ivec2 size = FitSize(whole, maxSize);
		if (size != whole)
			return { size.x, size.y, ToBytes(Average(pixels.get(), whole, size)) };
		return { size.x, size.y, { pixels.get(), pixels.get() + 4 * static_cast<size_t>(size.x) * size.y } };
	}

	glm::ivec2 Image::ReadSize(const std::filesystem::path& file)
	{
		glm::ivec2 size(0);
		int channels = 0;
		return stbi_info(Paths::ToUtf8(file).c_str(), &size.x, &size.y, &channels) ? size : glm::ivec2(0);
	}

	bool Image::Write(const std::filesystem::path& file) const
	{
		return !IsEmpty() && stbi_write_png(Paths::ToUtf8(file).c_str(), Width, Height, 4, Pixels.data(), 4 * Width) != 0;
	}

	void Image::Shrink(int maxSize)
	{
		const glm::ivec2 size = FitSize({ Width, Height }, maxSize);
		if (IsEmpty() || size == glm::ivec2(Width, Height)) return;
		Pixels = ToBytes(Average(Pixels.data(), { Width, Height }, size));
		Width = size.x;
		Height = size.y;
	}

	void Image::Flip()
	{
		const std::ptrdiff_t row = 4 * static_cast<std::ptrdiff_t>(Width);
		for (int y = 0; y < Height / 2; y++)
			std::swap_ranges(Pixels.begin() + y * row, Pixels.begin() + (y + 1) * row, Pixels.end() - (y + 1) * row);
	}
}
