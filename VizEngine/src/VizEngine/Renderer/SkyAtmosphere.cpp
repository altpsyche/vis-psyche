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
#include "VizEngine/Log.h"

#include <glad/glad.h>
#include <gtc/matrix_transform.hpp>
#include <algorithm>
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
	};

	// Files can contain any number
	static Atmosphere Limit(Atmosphere a)
	{
		for (glm::vec3* color : { &a.SkyColor, &a.HazeColor, &a.GroundColor, &a.SunsetColor, &a.NightColor })
			*color = glm::clamp(*color, 0.0f, 1.0f);
		a.Air = glm::clamp(a.Air, 0.0f, 10.0f);
		a.Haze = glm::clamp(a.Haze, 0.0f, 10.0f);
		a.SunSize = glm::clamp(a.SunSize, 0.1f, 10.0f);
		a.Brightness = glm::clamp(a.Brightness, 0.0f, 10.0f);
		a.Sunset = glm::clamp(a.Sunset, 0.0f, 1.0f);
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
		return n;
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

	void SkyAtmosphere::Update(const Atmosphere& atmosphere, const glm::vec3& toSun, const glm::vec3& sunColor,
		Renderer& renderer, FullscreenQuad& quad)
	{
		if (!m_IsValid) return;

		// Edited shaders change the result too (Chapter 57)
		if (atmosphere == m_LastAtmosphere && toSun == m_LastToSun && sunColor == m_LastSunColor
			&& Shader::GetBuildCount() == m_LastShaderCount)
			return;
		m_LastAtmosphere = atmosphere;
		m_LastToSun = toSun;
		m_LastSunColor = sunColor;
		m_LastShaderCount = Shader::GetBuildCount();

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

		m_TransmittanceFramebuffer->Bind();
		setAir(*m_TransmittanceShader);
		quad.Render();
		m_Transmittance->Bind(0);

		m_ManyFramebuffer->Bind();
		setAir(*m_ManyShader);
		m_ManyShader->SetVec3("u_AtmosphereGround", a.GroundColor);
		m_ManyShader->SetFloat("u_SunRadius", n.SunRadius);
		quad.Render();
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

		// The sky as a cubemap, with smaller and smaller versions of it
		const Texture& cubemap = *m_Sky->GetCubemap();
		m_CubemapFramebuffer->Bind();
		m_CubemapShader->Bind();
		m_CubemapShader->SetVec3("u_SunDirection", toSun);
		DrawFaces(*m_CubemapShader, cubemap, 0);
		cubemap.Bind(0);
		glGenerateMipmap(GL_TEXTURE_CUBE_MAP);

		// The two maps for image-based lighting (Chapter 38), with fewer samples from smaller versions.
		// The computed sky has no small bright spots, so this is enough
		m_IrradianceShader->Bind();
		m_IrradianceShader->SetFloat("u_SampleDelta", 0.1f);
		m_IrradianceShader->SetFloat("u_SampleLevel", 2.0f);
		DrawFaces(*m_IrradianceShader, *m_Sky->GetIrradianceMap(), 0);

		m_PrefilterShader->Bind();
		m_PrefilterShader->SetInt("u_SampleCount", 128);
		m_PrefilterShader->SetFloat("u_LevelAtFullRoughness", 4.0f);
		for (int level = 0; level < s_ReflectionLevels; level++)
		{
			m_PrefilterShader->SetFloat("u_Roughness", level / static_cast<float>(s_ReflectionLevels - 1));
			DrawFaces(*m_PrefilterShader, *m_Sky->GetPrefilteredMap(), level);
		}

		m_CubemapFramebuffer->Unbind();
		renderer.EnableDepthTest();
		renderer.PopViewport();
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

		renderer.SetDepthFunc(GL_LEQUAL);  // The largest depth is allowed
		renderer.SetDepthMask(false);
		quad.Render();
		renderer.SetDepthMask(true);
		renderer.SetDepthFunc(GL_LESS);
	}
}
