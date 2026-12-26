// VizEngine/src/VizEngine/Renderer/SkyAtmosphere.cpp

#include "SkyAtmosphere.h"
#include "Sky.h"
#include "VizEngine/OpenGL/Framebuffer.h"
#include "VizEngine/OpenGL/FullscreenQuad.h"
#include "VizEngine/OpenGL/IndexBuffer.h"
#include "VizEngine/OpenGL/Renderer.h"
#include "VizEngine/OpenGL/Shader.h"
#include "VizEngine/OpenGL/Texture.h"
#include "VizEngine/OpenGL/VertexArray.h"
#include "VizEngine/Core/Camera.h"
#include "VizEngine/Core/Mesh.h"
#include "VizEngine/Core/Scene.h"
#include "VizEngine/Log.h"

#include <glad/glad.h>
#include <gtc/matrix_transform.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <exception>

namespace VizEngine
{
	// Mip levels of the map for reflections, one per roughness. As in CubemapUtils (Chapter 38)
	static constexpr int s_ReflectionLevels = 5;

	/**
	 * The component, translated into what atmosphere.glsl needs.
	 */
	struct AtmosphereNumbers
	{
		glm::vec3 AirScattering;     // Per kilometer, at the ground
		glm::vec3 OzoneAbsorption;   // Per kilometer, at a height of 25 km
		glm::vec3 HazeScattering;
		float HazeAbsorption;
		float SunRadius;             // In radians
		glm::vec3 SunsetColor;       // With a brightness of 1
		float Sunset;                // 0 while the sun is high
		glm::vec3 NightColor;        // Black during the day
		float Night;                 // For the stars and the moon. 0 until the last sunlight is gone
	};

	// Files can contain any number
	static Atmosphere Limit(Atmosphere a)
	{
		for (glm::vec3* color : { &a.SkyColor, &a.HazeColor, &a.GroundColor, &a.SunsetColor, &a.NightColor, &a.MoonColor })
			*color = glm::clamp(*color, 0.0f, 1.0f);
		a.Air = glm::clamp(a.Air, 0.0f, 10.0f);
		a.Haze = glm::clamp(a.Haze, 0.0f, 10.0f);
		a.SunSize = glm::clamp(a.SunSize, 0.1f, 10.0f);
		a.Brightness = glm::clamp(a.Brightness, 0.0f, 10.0f);
		a.Sunset = glm::clamp(a.Sunset, 0.0f, 1.0f);
		a.DayMinutes = glm::clamp(a.DayMinutes, 0.0f, 120.0f);
		a.NoonHeight = glm::clamp(a.NoonHeight, 5.0f, 90.0f);
		a.Stars = glm::clamp(a.Stars, 0.0f, 1.0f);
		a.StarBrightness = glm::clamp(a.StarBrightness, 0.0f, 10.0f);
		a.Twinkling = glm::clamp(a.Twinkling, 0.0f, 1.0f);
		a.MoonBrightness = glm::clamp(a.MoonBrightness, 0.0f, 10.0f);
		a.MoonSize = glm::clamp(a.MoonSize, 0.1f, 20.0f);
		a.MoonPhase = glm::clamp(a.MoonPhase, 0.0f, 1.0f);
		return a;
	}

	static AtmosphereNumbers GetNumbers(const Atmosphere& a, const glm::vec3& toSun)
	{
		AtmosphereNumbers n;
		n.AirScattering = a.SkyColor * a.Air * 0.0331f;
		n.OzoneAbsorption = glm::vec3(0.00065f, 0.00188f, 0.000085f) * a.Air;
		n.HazeScattering = a.HazeColor * a.Haze * 0.004f;
		n.HazeAbsorption = 0.00044f * a.Haze;
		n.SunRadius = glm::radians(0.5f * a.SunSize);

		const float height = glm::degrees(std::asin(glm::clamp(toSun.y, -1.0f, 1.0f)));

		// A black color has no brightness that we could bring to 1
		const float brightness = glm::dot(a.SunsetColor, glm::vec3(0.2126f, 0.7152f, 0.0722f));
		n.SunsetColor = brightness > 0.0f ? a.SunsetColor / brightness : glm::vec3(1.0f);
		n.Sunset = brightness > 0.0f ? a.Sunset * (1.0f - glm::smoothstep(2.0f, 16.0f, height)) : 0.0f;

		n.NightColor = a.NightColor * (1.0f - glm::smoothstep(-8.0f, 4.0f, height));

		const float sunRadius = 0.5f * a.SunSize;
		n.Night = 1.0f - glm::smoothstep(-sunRadius - 8.0f, -sunRadius, height);
		return n;
	}

	/**
	 * The sky as it stands at this hour. First column: towards the sun. Second: where the sun goes.
	 * Third: the axis around which everything turns.
	 */
	static glm::mat3 GetSkyAxes(const Atmosphere& a)
	{
		// Without North, the sun rises at +X, and noon is on the side of +Z
		const float noon = glm::radians(a.NoonHeight);
		const glm::mat3 turn = glm::mat3(glm::rotate(glm::mat4(1.0f), glm::radians(a.North), glm::vec3(0.0f, 1.0f, 0.0f)));
		const glm::vec3 toEast = turn * glm::vec3(1.0f, 0.0f, 0.0f);
		const glm::vec3 toNoon = turn * glm::vec3(0.0f, std::sin(noon), std::cos(noon));

		// A circle through both, with a full turn in 24 hours
		const float angle = glm::radians((a.Hour - 6.0f) * 15.0f);
		const glm::vec3 toSun = std::cos(angle) * toEast + std::sin(angle) * toNoon;
		const glm::vec3 side = std::cos(angle) * toNoon - std::sin(angle) * toEast;
		return glm::mat3(toSun, side, glm::cross(toSun, side));
	}

	SkyAtmosphere::SkyAtmosphere()
	{
		try
		{
			m_TransmittanceShader = std::make_shared<Shader>("resources/shaders/atmosphere_transmittance.shader");
			m_ManyShader = std::make_shared<Shader>("resources/shaders/atmosphere_many.shader");
			m_SkyShader = std::make_shared<Shader>("resources/shaders/atmosphere_sky.shader");
			m_CubemapShader = std::make_shared<Shader>("resources/shaders/atmosphere_cubemap.shader");
			m_IrradianceShader = std::make_shared<Shader>("resources/shaders/irradiance_convolution.shader");
			m_PrefilterShader = std::make_shared<Shader>("resources/shaders/prefilter_environment.shader");
			m_ScreenShader = std::make_shared<Shader>("resources/shaders/atmosphere_screen.shader");
		}
		catch (const std::exception& e)
		{
			VP_CORE_ERROR("SkyAtmosphere: Failed to load shaders: {}", e.what());
			return;
		}

		m_Cube = Mesh::CreateCube();
		m_IsValid = CreateTextures();
	}

	bool SkyAtmosphere::CreateTextures()
	{
		bool isComplete = true;
		auto createTable = [&](int width, int height, const char* name,
			std::shared_ptr<Texture>& texture, std::shared_ptr<Framebuffer>& framebuffer)
		{
			texture = std::make_shared<Texture>(width, height, GL_RGBA16F, GL_RGBA, GL_FLOAT);
			texture->SetName(name);
			framebuffer = std::make_shared<Framebuffer>(width, height);
			framebuffer->AttachColorTexture(texture);
			framebuffer->SetName(name);
			isComplete &= framebuffer->IsComplete();
		};
		// The shaders repeat these sizes
		createTable(256, 64, "Atmosphere transmittance", m_Transmittance, m_TransmittanceFramebuffer);
		createTable(32, 32, "Atmosphere many times", m_Many, m_ManyFramebuffer);
		createTable(192, 108, "Atmosphere sky", m_SkyTable, m_SkyFramebuffer);

		auto createCubemap = [](int size, bool hasLevels, const char* name)
		{
			auto cubemap = std::make_shared<Texture>(size, true);
			cubemap->SetName(name);
			if (hasLevels)
			{
				glBindTexture(GL_TEXTURE_CUBE_MAP, cubemap->GetID());
				glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
				glGenerateMipmap(GL_TEXTURE_CUBE_MAP);
				glBindTexture(GL_TEXTURE_CUBE_MAP, 0);
			}
			return cubemap;
		};
		m_Sky = std::make_shared<Sky>(createCubemap(128, true, "Atmosphere cubemap"),
			createCubemap(32, false, "Atmosphere irradiance"), createCubemap(128, true, "Atmosphere reflections"));

		// DrawFaces() attaches the faces, one after the other
		m_CubemapFramebuffer = std::make_shared<Framebuffer>(128, 128);
		m_CubemapFramebuffer->Bind();
		m_CubemapFramebuffer->SetName("Atmosphere cubemap");
		m_CubemapFramebuffer->Unbind();

		if (!isComplete)
			VP_CORE_ERROR("SkyAtmosphere: Framebuffers not complete!");
		return isComplete;
	}

	void SkyAtmosphere::AdvanceTime(Scene& scene, float deltaTime)
	{
		for (auto [entity, atmosphere] : scene.GetRegistry().view<Atmosphere>(entt::exclude<Inactive>).each())
		{
			const float minutes = Limit(atmosphere).DayMinutes;
			if (atmosphere.UseTime && minutes > 0.0f)
				atmosphere.Hour = std::fmod(atmosphere.Hour + deltaTime * 24.0f / (minutes * 60.0f), 24.0f);
		}
	}

	glm::vec3 SkyAtmosphere::GetSunDirection(const Atmosphere& atmosphere)
	{
		return glm::normalize(GetSkyAxes(Limit(atmosphere))[0]);
	}

	glm::vec3 SkyAtmosphere::GetSunlight(const Atmosphere& atmosphere, const glm::vec3& toSun)
	{
		const AtmosphereNumbers n = GetNumbers(Limit(atmosphere), toSun);
		constexpr float ground = 6360.0f;
		constexpr float top = 6460.0f;

		// The same as in atmosphere_transmittance.shader, but only for this one ray from the ground
		const float up = std::max(toSun.y, 0.0f);
		const float distance = -ground * up + std::sqrt(ground * ground * (up * up - 1.0f) + top * top);
		constexpr int steps = 40;
		glm::vec3 loss(0.0f);
		for (int i = 0; i < steps; i++)
		{
			const float t = distance * (i + 0.5f) / steps;
			const float height = std::sqrt(ground * ground + t * t + 2.0f * ground * t * up) - ground;
			loss += n.AirScattering * std::exp(-height / 8.0f)
				+ (n.HazeScattering + n.HazeAbsorption) * std::exp(-height / 1.2f)
				+ n.OzoneAbsorption * std::max(1.0f - std::abs(height - 25.0f) / 15.0f, 0.0f);
		}
		glm::vec3 light = glm::exp(-loss * distance / static_cast<float>(steps));

		// Sunlight() in atmosphere.glsl: the disk sets slowly
		light *= glm::smoothstep(-n.SunRadius, n.SunRadius, toSun.y);

		// TintSunset() in atmosphere.glsl, in the direction of the sun
		const float height = std::abs(std::asin(glm::clamp(toSun.y, -1.0f, 1.0f)));
		const float brightness = glm::dot(light, glm::vec3(0.2126f, 0.7152f, 0.0722f));
		return glm::mix(light, n.SunsetColor * brightness, n.Sunset * std::exp(-height / glm::radians(14.0f)));
	}

	glm::vec3 SkyAtmosphere::GetMoonlight(const Atmosphere& atmosphere, const glm::vec3& toSun)
	{
		// The air does the same to it as to sunlight, but the sunset is only for the sun
		Atmosphere a = Limit(atmosphere);
		const float night = GetNumbers(a, toSun).Night;
		a.SunSize = a.MoonSize;
		a.Sunset = 0.0f;

		// Much brighter than a real moon next to this sun, because the exposure stays the same at night
		constexpr float brightness = 0.2f;
		return a.MoonColor * a.MoonBrightness * a.MoonPhase * brightness * night * GetSunlight(a, -toSun);
	}

	void SkyAtmosphere::Update(const Atmosphere& atmosphere, const glm::vec3& toSun, const glm::vec3& sunColor,
		Renderer& renderer, FullscreenQuad& quad)
	{
		if (!m_IsValid) return;

		// The hour changes nothing but the direction of the sun, and that one has a test of its own
		Atmosphere compare = atmosphere;
		compare.Hour = m_LastAtmosphere.Hour;

		// Edited shaders change the result too (Chapter 57). The sun may only get 2 degrees ahead of its light
		const bool isNew = compare != m_LastAtmosphere || sunColor != m_LastSunColor
			|| Shader::GetBuildCount() != m_LastShaderCount
			|| glm::dot(toSun, m_LightToSun) < std::cos(glm::radians(2.0f));

		m_LastAtmosphere = atmosphere;
		m_LastToSun = toSun;
		m_LastSunColor = sunColor;
		m_LastShaderCount = Shader::GetBuildCount();

		if (isNew || (m_NextPart == s_LightParts && toSun != m_LightToSun))
			m_NextPart = 0;
		if (m_NextPart == s_LightParts) return;

		const Atmosphere a = Limit(atmosphere);
		const AtmosphereNumbers n = GetNumbers(a, toSun);
		auto setAir = [&](Shader& shader)
		{
			shader.Bind();
			shader.SetVec3("u_AirScattering", n.AirScattering);
			shader.SetVec3("u_OzoneAbsorption", n.OzoneAbsorption);
			shader.SetVec3("u_HazeScattering", n.HazeScattering);
			shader.SetFloat("u_HazeAbsorption", n.HazeAbsorption);
		};

		renderer.PushViewport();
		renderer.DisableDepthTest();

		// Each table needs the ones before it. No table may be readable while a shader writes into it,
		// and all three still are, from the last frame
		for (int slot = 0; slot < 3; slot++)
		{
			glActiveTexture(GL_TEXTURE0 + slot);
			glBindTexture(GL_TEXTURE_2D, 0);
		}

		// The first two tables contain all directions of the sun, so they stay when it moves
		if (isNew)
		{
			m_TransmittanceFramebuffer->Bind();
			setAir(*m_TransmittanceShader);
			quad.Render();
		}
		m_Transmittance->Bind(0);

		if (isNew)
		{
			m_ManyFramebuffer->Bind();
			setAir(*m_ManyShader);
			m_ManyShader->SetVec3("u_AtmosphereGround", a.GroundColor);
			m_ManyShader->SetFloat("u_SunRadius", n.SunRadius);
			quad.Render();
		}
		m_Many->Bind(1);

		m_SkyFramebuffer->Bind();
		setAir(*m_SkyShader);
		m_SkyShader->SetVec3("u_AtmosphereGround", a.GroundColor);
		m_SkyShader->SetFloat("u_SunRadius", n.SunRadius);
		m_SkyShader->SetVec3("u_SunDirection", toSun);
		m_SkyShader->SetVec3("u_SunColor", sunColor);
		m_SkyShader->SetVec3("u_SunsetColor", n.SunsetColor);
		m_SkyShader->SetFloat("u_Sunset", n.Sunset);
		m_SkyShader->SetVec3("u_NightColor", n.NightColor);
		m_SkyShader->SetFloat("u_Brightness", a.Brightness);
		quad.Render();
		m_SkyTable->Bind(2);

		m_CubemapFramebuffer->Bind();
		do
			UpdateLight(m_NextPart++);
		while (isNew && m_NextPart < s_LightParts);

		m_CubemapFramebuffer->Unbind();
		renderer.EnableDepthTest();
		renderer.PopViewport();
	}

	void SkyAtmosphere::UpdateLight(int part)
	{
		const Texture& cubemap = *m_Sky->GetCubemap();

		// The two maps for image-based lighting (Chapter 38), with fewer samples from smaller versions.
		// The computed sky has no small bright spots, so this is enough
		auto drawReflections = [&](int level)
		{
			m_PrefilterShader->Bind();
			// Without roughness, all samples would read the same point
			m_PrefilterShader->SetInt("u_SampleCount", level == 0 ? 1 : 128);
			m_PrefilterShader->SetFloat("u_LevelAtFullRoughness", 4.0f);
			m_PrefilterShader->SetFloat("u_Roughness", level / static_cast<float>(s_ReflectionLevels - 1));
			DrawFaces(*m_PrefilterShader, *m_Sky->GetPrefilteredMap(), level);
		};

		// The parts have about the same cost. All of them use the cubemap of the first one,
		// so they belong to the same moment
		if (part == 0)
		{
			// The sky as a cubemap, with smaller and smaller versions of it
			m_LightToSun = m_LastToSun;
			m_CubemapShader->Bind();
			m_CubemapShader->SetVec3("u_SunDirection", m_LightToSun);
			DrawFaces(*m_CubemapShader, cubemap, 0);
			cubemap.Bind(0);
			glGenerateMipmap(GL_TEXTURE_CUBE_MAP);
			drawReflections(0);
		}
		else if (part == 1)
		{
			cubemap.Bind(0);
			m_IrradianceShader->Bind();
			m_IrradianceShader->SetFloat("u_SampleDelta", 0.1f);
			m_IrradianceShader->SetFloat("u_SampleLevel", 2.0f);
			DrawFaces(*m_IrradianceShader, *m_Sky->GetIrradianceMap(), 0);
		}
		else
		{
			cubemap.Bind(0);
			for (int level = 1; level < s_ReflectionLevels; level++)
				drawReflections(level);
		}
	}

	void SkyAtmosphere::DrawFaces(Shader& shader, const Texture& cubemap, int level)
	{
		// Forward and up for each face, as in CubemapUtils (Chapter 30)
		static const glm::vec3 s_Forward[] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
		static const glm::vec3 s_Up[] = { { 0, -1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 }, { 0, -1, 0 }, { 0, -1, 0 } };

		const int size = cubemap.GetWidth() >> level;
		glViewport(0, 0, size, size);
		shader.SetMatrix4fv("u_Projection", glm::perspective(glm::radians(90.0f), 1.0f, 0.1f, 10.0f));
		m_Cube->Bind();
		for (int face = 0; face < 6; face++)
		{
			shader.SetMatrix4fv("u_View", glm::lookAt(glm::vec3(0.0f), s_Forward[face], s_Up[face]));
			glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
				GL_TEXTURE_CUBE_MAP_POSITIVE_X + face, cubemap.GetID(), level);
			glDrawElements(GL_TRIANGLES, m_Cube->GetIndexBuffer().GetCount(), GL_UNSIGNED_INT, nullptr);
		}
	}

	void SkyAtmosphere::Render(const Camera& camera, Renderer& renderer, FullscreenQuad& quad)
	{
		if (!m_IsValid) return;

		const Atmosphere a = Limit(m_LastAtmosphere);
		const AtmosphereNumbers n = GetNumbers(a, m_LastToSun);

		// Without its position, the camera only turns
		const glm::mat4 view = glm::mat4(glm::mat3(camera.GetViewMatrix()));

		m_Transmittance->Bind(0);
		m_SkyTable->Bind(2);
		m_ScreenShader->Bind();
		m_ScreenShader->SetMatrix4fv("u_InverseViewProjection", glm::inverse(camera.GetProjectionMatrix() * view));
		m_ScreenShader->SetVec3("u_SunDirection", m_LastToSun);
		m_ScreenShader->SetVec3("u_SunColor", m_LastSunColor);
		m_ScreenShader->SetFloat("u_SunRadius", n.SunRadius);
		m_ScreenShader->SetVec3("u_SunsetColor", n.SunsetColor);
		m_ScreenShader->SetFloat("u_Sunset", n.Sunset);

		// The night (Chapter 58d)
		const glm::mat3 axes = GetSkyAxes(a);
		const glm::vec3 right = glm::cross(axes[2], -m_LastToSun);  // No length if both are parallel
		const std::chrono::duration<double> time = std::chrono::steady_clock::now().time_since_epoch();
		m_ScreenShader->SetFloat("u_Night", n.Night);
		m_ScreenShader->SetMatrix3fv("u_ToStars", glm::transpose(axes));
		m_ScreenShader->SetFloat("u_Stars", a.Stars);
		m_ScreenShader->SetFloat("u_StarBrightness", a.StarBrightness);
		m_ScreenShader->SetFloat("u_Twinkling", a.Twinkling);
		m_ScreenShader->SetFloat("u_Time", static_cast<float>(std::fmod(time.count(), 3600.0)));  // A float is not exact for large numbers
		m_ScreenShader->SetVec3("u_MoonColor", a.MoonColor * a.MoonBrightness);
		m_ScreenShader->SetFloat("u_MoonRadius", glm::radians(0.5f * a.MoonSize));
		m_ScreenShader->SetFloat("u_MoonPhase", a.MoonPhase);
		m_ScreenShader->SetVec3("u_MoonRight", glm::length(right) > 0.001f ? glm::normalize(right) : glm::vec3(1.0f, 0.0f, 0.0f));

		renderer.SetDepthFunc(GL_LEQUAL);  // The largest depth is allowed
		renderer.SetDepthMask(false);
		quad.Render();
		renderer.SetDepthMask(true);
		renderer.SetDepthFunc(GL_LESS);
	}
}
