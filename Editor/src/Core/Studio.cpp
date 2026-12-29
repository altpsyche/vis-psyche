// Editor/src/Core/Studio.cpp

#include "Studio.h"
#include "AssetList.h"
#include "SceneEditing.h"

#include <VizEngine/Core/Assets.h>
#include <VizEngine/Core/Components.h>
#include <VizEngine/Core/Light.h>
#include <VizEngine/Core/Mesh.h>
#include <VizEngine/Engine.h>
#include <VizEngine/OpenGL/CubemapUtils.h>
#include <VizEngine/Renderer/RenderView.h>
#include <VizEngine/Renderer/SceneState.h>

#include <algorithm>
#include <cfloat>
#include <cmath>

namespace Editor
{
	using VizEngine::Assets;
	using VizEngine::Engine;
	using VizEngine::Scene;

	static constexpr float s_Radius = 10.0f;  // The shadow map reaches 15 m to each side (Chapter 62)
	static constexpr float s_ViewAngle = 30.0f;

	VizEngine::Camera FitCamera(const std::vector<glm::vec3>& points, const StudioAngle& angle)
	{
		VizEngine::Camera camera(s_ViewAngle, 1.0f, 0.5f, 10.0f * s_Radius);
		camera.SetRotation(glm::radians(-angle.Pitch), glm::radians(angle.Yaw + 180.0f));  // It looks back at us

		// How far the picture reaches to each side at a distance of 1, with a small border
		const float reach = std::tan(glm::radians(0.5f * s_ViewAngle)) / 1.08f;
		const glm::vec3 axes[] = { camera.GetRight(), camera.GetUp() };

		// A camera that sees everything on one side can stand on any line along this side. Two sides give a cross,
		// and there both touch the edge of the picture
		glm::vec3 place(0.0f);
		float distance = 0.0f;
		for (const glm::vec3& axis : axes)
		{
			float low = -FLT_MAX, high = -FLT_MAX;
			for (const glm::vec3& point : points)
			{
				const float side = glm::dot(point, axis), depth = glm::dot(point, camera.GetForward());
				low = std::max(low, -side - reach * depth);
				high = std::max(high, side - reach * depth);
			}
			place += 0.5f * (high - low) * axis;
			distance = std::max(distance, 0.5f * (high + low) / reach);
		}
		camera.SetPosition(place - distance * camera.GetForward());
		return camera;
	}

	void StudioAngle::Turn(float yaw, float pitch)
	{
		Yaw = std::remainder(Yaw + yaw, 360.0f);
		Pitch = std::clamp(Pitch + pitch, -85.0f, 85.0f);
	}

	std::string FillStudio(Scene& scene, const std::string& id, std::vector<glm::vec3>& points, const std::string& shape)
	{
		entt::registry& registry = scene.GetRegistry();
		entt::entity object = entt::null;
		if (GetAssetKind(id) == AssetKind::Material)
		{
			object = scene.Add(Assets::GetMesh(shape), "Material");
			registry.get<VizEngine::MeshRenderer>(object).Surface = Assets::GetMaterial(id);
			if (shape.starts_with("builtin/plane"))  // It lies on the ground. Nobody would see much of it
				registry.get<VizEngine::Transform>(object).SetRotationDegrees(glm::vec3(90.0f, 0.0f, 0.0f));
			if (Assets::GetBrokenFiles().contains(id)) return id + " cannot be loaded. The console says why.";
		}
		else
		{
			const EditResult result = CreateFromAsset(scene, id, entt::null, glm::vec3(0.0f), {});
			if (result.Entities.empty()) return result.Fault;
			object = result.Entities.front();
		}

		// The studio has its own light. With a lamp or a sun inside, a prefab would look different from its neighbors
		registry.clear<VizEngine::DirectionalLight, VizEngine::PointLight, VizEngine::Environment>();

		// All points of the meshes (Chapter 71e). The corners of a box around a ball are far outside of it
		points.clear();
		scene.UpdateWorldTransforms();
		for (auto [entity, world, mesh] :
			registry.view<const VizEngine::WorldTransform, const VizEngine::MeshRenderer>(entt::exclude<VizEngine::Inactive, VizEngine::Instances>).each())
		{
			if (!mesh.MeshPtr) continue;
			for (const glm::vec3& point : mesh.MeshPtr->GetTriangles().Points)
				points.push_back(glm::vec3(world.Matrix * glm::vec4(point, 1.0f)));
		}
		glm::vec3 low(FLT_MAX), high(-FLT_MAX);
		for (const glm::vec3& point : points)
		{
			low = glm::min(low, point);
			high = glm::max(high, point);
		}
		const glm::vec3 middle = 0.5f * (low + high);
		const float radius = 0.5f * glm::length(high - low);
		if (points.empty() || radius == 0.0f || !registry.all_of<VizEngine::Transform>(object)) return "There is nothing to see in " + id + ".";

		// The shadow map has a fixed size. A house would be larger, and the shadow of a bottle a few pixels
		const float scale = s_Radius / radius;
		const entt::entity stage = scene.Create("Stage");
		VizEngine::Transform& transform = registry.emplace<VizEngine::Transform>(stage);
		transform.Scale = glm::vec3(scale);
		transform.Position = -scale * middle;
		scene.SetParent(object, stage, false);
		for (glm::vec3& point : points)
			point = scale * (point - middle);
		return "";
	}

	// Grey, with two bright areas as the lamps of a photographer. Metal shows only what is around it
	static std::shared_ptr<VizEngine::Sky> CreateSky()
	{
		constexpr int width = 128, height = 64;  // All directions. The lowest row looks down
		std::vector<unsigned char> pixels;
		for (int y = 0; y < height; y++)
		{
			for (int x = 0; x < width; x++)
			{
				const float up = (static_cast<float>(y) + 0.5f) / height;
				const int turn = x % (width / 2);  // The same in front and at the back, or one side of an object would be dark
				const bool isLamp = y > 34 && y < 54 && turn > 4 && turn < 22;
				const auto grey = static_cast<unsigned char>(isLamp ? 255.0f : 90.0f + 80.0f * up);
				pixels.insert(pixels.end(), 3, grey);
			}
		}
		const auto photo = std::make_shared<VizEngine::Texture>(pixels.data(), width, height, 3, VizEngine::TextureUse::Color);
		const auto cubemap = VizEngine::CubemapUtils::EquirectangularToCubemap(photo, 128);
		return cubemap ? std::make_shared<VizEngine::Sky>(cubemap) : nullptr;
	}

	std::string Studio::Fill(const std::string& id, const std::string& shape)
	{
		if (!m_Scene)
		{
			m_Scene = &Engine::Get().AddScene("Studio");
			m_View = &Engine::Get().AddView("Studio", PictureSize, PictureSize, m_Scene);
			m_Sky = CreateSky();
		}
		Clear();
		Scene& scene = m_Scene->Contents;
		if (const std::string fault = FillStudio(scene, id, m_Points, shape); !fault.empty())
		{
			Clear();
			return fault;
		}

		m_Sun = scene.Create("Sun");
		scene.GetRegistry().emplace<VizEngine::DirectionalLight>(m_Sun).Diffuse = glm::vec3(4.0f);
		auto& environment = scene.GetRegistry().emplace<VizEngine::Environment>(scene.Create("Sky"));
		environment.SkyPtr = m_Sky;
		environment.IBLIntensity = 2.0f;
		environment.GroundIntensity = 0.0f;  // Our sky goes all around
		m_View->ForgetLastFrame();
		return "";
	}

	bool Studio::Look(const StudioAngle& angle)
	{
		if (!IsFilled()) return false;
		const VizEngine::Camera camera = FitCamera(m_Points, angle);
		// From the upper left, wherever we stand. Otherwise, the back of an object would be dark
		m_Scene->Contents.GetRegistry().get<VizEngine::DirectionalLight>(m_Sun).Direction =
			glm::normalize(camera.GetForward() + 0.7f * camera.GetRight() - camera.GetUp());
		m_View->Backdrop = Background;
		m_View->ActiveCamera = camera;
		return true;
	}

	bool Studio::IsFilled() const
	{
		return m_Scene && m_Scene->Contents.GetRegistry().valid(m_Sun);
	}

	void Studio::Clear()
	{
		if (m_Scene) m_Scene->Contents.Clear();
	}

	const std::shared_ptr<VizEngine::Texture>& Studio::GetPicture() const
	{
		static const std::shared_ptr<VizEngine::Texture> s_None;
		return m_View ? m_View->Picture : s_None;
	}
}
