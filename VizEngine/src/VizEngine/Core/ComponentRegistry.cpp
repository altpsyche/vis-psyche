#include "ComponentRegistry.h"
#include "Components.h"
#include "Light.h"
#include "VizEngine/Renderer/EntityShapes.h"
#include "VizEngine/Log.h"

#include <algorithm>
#include <set>

namespace VizEngine
{
	static std::deque<ComponentType> s_Types;   // Builders point into it, and a deque does not move its elements
	static ComponentType s_Refused;             // The builder of a refused type has to write somewhere
	static std::set<entt::id_type> s_Ignored;
	static std::set<entt::id_type> s_Warned;    // Already in the log

	static void RegisterEngineComponents()
	{
		ComponentRegistry::Register<Name>("Name")
			.Field("Value", &Name::Value)
			.NotRemovable();  // The object list needs it
		ComponentRegistry::Register<Transform>("Transform")
			.Field("Position", &Transform::Position)
			.Degrees("Rotation", &Transform::Rotation)
			.Field("Scale", &Transform::Scale, { 0.001f, 100.0f, 0.01f });
		ComponentRegistry::Register<MeshRenderer>("MeshRenderer")
			.Field("Mesh", &MeshRenderer::MeshPtr)
			.Field("Material", &MeshRenderer::Surface);
		ComponentRegistry::Register<PointLight>("PointLight")
			.Field("Diffuse", &PointLight::Diffuse, { 0.0f, 100.0f, 0.05f })
			.Field("Constant", &PointLight::Constant, { 0.0f, 2.0f })
			.Field("Linear", &PointLight::Linear, { 0.0f, 1.0f })
			.Field("Quadratic", &PointLight::Quadratic, { 0.0f, 1.0f })
			.Field("Range", &PointLight::Range, { 0.0f, 50.0f })
			.Shape<&DrawPointLight>();  // Chapter 71b
		ComponentRegistry::Register<DirectionalLight>("DirectionalLight")
			.Field("Direction", &DirectionalLight::Direction, { -1.0f, 1.0f, 0.01f })
			.Field("Diffuse", &DirectionalLight::Diffuse, { 0.0f, 100.0f, 0.05f })
			.Shape<&DrawSun>();
		ComponentRegistry::Register<CameraLens>("CameraLens")
			.Field("FOV", &CameraLens::FOV, { 10.0f, 90.0f })
			.Field("NearPlane", &CameraLens::NearPlane, { 0.01f, 5.0f })
			.Field("FarPlane", &CameraLens::FarPlane, { 10.0f, 1000.0f })
			.Shape<&DrawCamera>();

		ComponentRegistry::Register<SmoothMotion>("SmoothMotion");  // Its values are only for the next picture (Chapter 63b)

		ComponentRegistry::Register<Environment>("Environment")
			.Field("Sky", &Environment::SkyPtr)
			.Field("IBLIntensity", &Environment::IBLIntensity, { 0.0f, 2.0f })
			.Color("GroundColor", &Environment::GroundColor)
			.Field("GroundIntensity", &Environment::GroundIntensity, { 0.0f, 1.0f })
			.Color("Background", &Environment::Background);
		ComponentRegistry::Register<Atmosphere>("Atmosphere")
			.Field("UseTime", &Atmosphere::UseTime)
			.Field("Hour", &Atmosphere::Hour, { 0.0f, 24.0f })
			.Field("DayMinutes", &Atmosphere::DayMinutes, { 0.0f, 120.0f })
			.Field("NoonHeight", &Atmosphere::NoonHeight, { 5.0f, 90.0f })
			.Field("North", &Atmosphere::North, { -180.0f, 180.0f })
			.Color("SkyColor", &Atmosphere::SkyColor)
			.Field("Air", &Atmosphere::Air, { 0.0f, 10.0f })
			.Color("HazeColor", &Atmosphere::HazeColor)
			.Field("Haze", &Atmosphere::Haze, { 0.0f, 10.0f })
			.Color("GroundColor", &Atmosphere::GroundColor)
			.Field("SunSize", &Atmosphere::SunSize, { 0.1f, 10.0f })
			.Field("Brightness", &Atmosphere::Brightness, { 0.0f, 10.0f })
			.Color("SunsetColor", &Atmosphere::SunsetColor)
			.Field("Sunset", &Atmosphere::Sunset, { 0.0f, 1.0f })
			.Color("NightColor", &Atmosphere::NightColor)
			.Field("Stars", &Atmosphere::Stars, { 0.0f, 1.0f })
			.Field("StarBrightness", &Atmosphere::StarBrightness, { 0.0f, 10.0f })
			.Field("Twinkling", &Atmosphere::Twinkling, { 0.0f, 1.0f })
			.Color("MoonColor", &Atmosphere::MoonColor)
			.Field("MoonBrightness", &Atmosphere::MoonBrightness, { 0.0f, 10.0f })
			.Field("MoonSize", &Atmosphere::MoonSize, { 0.1f, 20.0f })
			.Field("MoonPhase", &Atmosphere::MoonPhase, { 0.0f, 1.0f });
		ComponentRegistry::Register<PostProcessing>("PostProcessing")
			.Field("Exposure", &PostProcessing::Exposure, { 0.1f, 5.0f })
			// The order of the numbers in tonemapping.shader
			.Choice("ToneMapping", &PostProcessing::ToneMapping,
				{ "Reinhard", "Reinhard Extended", "Exposure", "ACES Filmic", "Uncharted 2" })
			.Field("WhitePoint", &PostProcessing::WhitePoint, { 1.0f, 20.0f })
			.Field("BloomThreshold", &PostProcessing::BloomThreshold, { 0.0f, 5.0f })
			.Field("BloomKnee", &PostProcessing::BloomKnee, { 0.0f, 1.0f })
			.Field("BloomIntensity", &PostProcessing::BloomIntensity, { 0.0f, 0.2f })
			.Field("BloomBlurPasses", &PostProcessing::BloomBlurPasses, { 1.0f, 10.0f })
			.Field("ColorGrading", &PostProcessing::ColorGrading)
			.Field("LUTContribution", &PostProcessing::LUTContribution, { 0.0f, 1.0f })
			.Field("Saturation", &PostProcessing::Saturation, { 0.0f, 2.0f })
			.Field("Contrast", &PostProcessing::Contrast, { 0.5f, 2.0f })
			.Field("Brightness", &PostProcessing::Brightness, { -0.5f, 0.5f });

		ComponentRegistry::Register<Disabled>("Disabled").NotInInspector();
		// Its matrices are only on the GPU. A copy uses the same buffer
		ComponentRegistry::Register<Instances>("Instances").NotInInspector().NotSaved();

		// Chapter 59
		ComponentRegistry::Register<Transient>("Transient").NotSaved();
		ComponentRegistry::Register<UnknownComponents>("UnknownComponents").NotInInspector().NotSaved();
		ComponentRegistry::Register<KeptEntry>("KeptEntry").NotInInspector().NotSaved();  // Chapter 69d
		ComponentRegistry::Register<KeptReferences>("KeptReferences").NotInInspector().NotSaved();
		ComponentRegistry::Register<KeptParent>("KeptParent").NotInInspector().NotSaved();
		ComponentRegistry::Register<MissingCube>("MissingCube").NotInInspector().NotSaved();
		ComponentRegistry::Ignore<Identity>();  // A copy gets its own, and a file has it next to the components

		// Scene::Duplicate() and the scene file treat them in their own way (Chapter 60)
		ComponentRegistry::Ignore<PrefabCopy>();
		ComponentRegistry::Ignore<PrefabPart>();

		// Scene writes these (Chapter 53)
		ComponentRegistry::Ignore<Hierarchy>();
		ComponentRegistry::Ignore<WorldTransform>();
		ComponentRegistry::Ignore<Inactive>();
	}

	const std::deque<ComponentType>& ComponentRegistry::GetAll()
	{
		// At the first use, so that it also works without an Engine, as in the tests
		static bool isFirst = true;
		if (isFirst)
		{
			isFirst = false;  // Before the call, because it comes back here
			RegisterEngineComponents();
		}
		return s_Types;
	}

	const ComponentType* ComponentRegistry::Find(const std::string& name)
	{
		for (const ComponentType& type : GetAll())
		{
			if (type.Name == name) return &type;
		}
		return nullptr;
	}

	void ComponentRegistry::ConnectHooks(entt::registry& registry)
	{
		for (const ComponentType& type : GetAll())
		{
			if (type.ConnectHook) type.ConnectHook(registry);
		}
	}

	ComponentType& ComponentRegistry::AddType(ComponentType type)
	{
		for (const ComponentType& other : GetAll())
		{
			if (other.Name != type.Name && other.ID != type.ID) continue;

			VP_CORE_ERROR("The component \"{}\" is registered twice, or two components have this name", type.Name);
			return s_Refused = std::move(type);
		}
		return s_Types.emplace_back(std::move(type));
	}

	void ComponentRegistry::KeepFirst(size_t count)
	{
		s_Types.resize(count);
		s_Refused = {};  // Its functions can come from the library too
	}

	void ComponentRegistry::IgnoreType(entt::id_type id)
	{
		s_Ignored.insert(id);
	}

	void ComponentRegistry::WarnAboutUnknown(const entt::registry& registry, entt::entity entity)
	{
		const auto& types = GetAll();
		for (const auto [id, storage] : registry.storage())
		{
			const entt::id_type type = storage.info().hash();
			if (!storage.contains(entity) || s_Ignored.contains(type)) continue;
			if (std::any_of(types.begin(), types.end(), [&](const ComponentType& known) { return known.ID == type; })) continue;

			if (s_Warned.insert(type).second)
				VP_CORE_WARN("Nobody has registered the component {}, so copies and files do not contain it", storage.info().name());
		}
	}
}
