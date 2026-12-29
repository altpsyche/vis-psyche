// VizEngine/src/VizEngine/Core/Components.h
// Chapter 52: Core Components — the parts that SceneObject was made of, and the lens of a camera.
// Chapter 53: Systems Architecture — Hierarchy, and the results of the world transform system.
// Chapter 56b: Shared Materials — many entities can use one material.
// Chapter 58b: Environment — the sky, and how the picture is finished.
// Chapter 58c: Sky and Atmosphere — a computed sky.
// Chapter 58d: Day and Night — the hour, the stars and the moon.
// Chapter 59: Scene Files — the ID of an entity, and what is not saved.
// Chapter 60: Prefabs — copies of a prefab, and the entities inside.
// Chapter 60b: Editing Prefabs — a part knows its copy.
// Chapter 63b: Fixed Time Step — SmoothMotion.
// Chapter 69d: Missing Prefabs — what is kept until a file comes back.
// Chapter 70d: Lists and Prefab References — a kept reference can be in a list.
// Transform, PointLight and DirectionalLight are components too. They stay in their own files.

#pragma once

#include "VizEngine/Core/Material.h"
#include "VizEngine/Core/Mesh.h"
#include "VizEngine/Core/Transform.h"
#include "VizEngine/Core/UUID.h"
#include "VizEngine/OpenGL/VertexBuffer.h"
#include <entt/entity/entity.hpp>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace VizEngine
{
	class Sky;
	struct Prefab;

	// Display name. The object list of the Sandbox shows the entities that have one
	struct Name
	{
		std::string Value;
	};

	// Draws a mesh at the Transform of the entity
	struct MeshRenderer
	{
		// Both are shared. A change of the material affects every entity that uses it (Chapter 56b)
		std::shared_ptr<Mesh> MeshPtr;
		std::shared_ptr<Material> Surface = std::make_shared<Material>();  // Never nullptr

		// What the renderer draws with: pink for a missing mesh. Surface stays, so that it is saved (Chapter 59)
		const Material& GetSurface() const
		{
			static const Material pink(glm::vec4(1.0f, 0.0f, 1.0f, 1.0f));
			return MeshPtr && MeshPtr->IsMissing() ? pink : *Surface;
		}
	};

	// Draws the mesh of the MeshRenderer once per matrix in the buffer (Chapter 35).
	// The buffer must be linked to that mesh. A Transform has no effect on the instances
	struct Instances
	{
		int Count = 0;
		std::shared_ptr<VertexBuffer> Matrices;
	};

	// What a camera needs besides a Transform
	struct CameraLens
	{
		float FOV = 45.0f;  // Vertical, in degrees
		float NearPlane = 0.1f;
		float FarPlane = 100.0f;
	};

	// The sky and the light that comes from it (Chapter 58b).
	// A scene uses one environment at a time: the renderer takes the newest one that is active
	struct Environment
	{
		std::shared_ptr<Sky> SkyPtr;  // nullptr: only the background color, and no light from the sky
		float IBLIntensity = 0.3f;
		glm::vec3 GroundColor = glm::vec3(0.15f, 0.15f, 0.2f);  // For surfaces that look down (Chapter 38)
		float GroundIntensity = 0.5f;
		glm::vec3 Background = glm::vec3(0.1f, 0.1f, 0.15f);
	};

	// A sky that is computed from the direction of the sun, the first active DirectionalLight (Chapter 58c).
	// Only works next to an Environment, whose own sky is then not used. The default is the sky of the Earth
	struct Atmosphere
	{
		// The hour decides where the sun is, instead of the Direction of the light (Chapter 58d)
		bool UseTime = false;
		float Hour = 17.0f;        // The sun rises at 6 and sets at 18
		float DayMinutes = 0.0f;   // How long a day takes. 0: the time stands still
		float NoonHeight = 50.0f;  // Of the sun, in degrees
		float North = 0.0f;        // Turns the path of the sun, in degrees. 0: north is -Z

		glm::vec3 SkyColor = glm::vec3(0.175f, 0.41f, 1.0f);  // The color that air scatters
		float Air = 1.0f;                                     // Amount
		glm::vec3 HazeColor = glm::vec3(1.0f);
		float Haze = 1.0f;                                    // Dust and water near the ground
		glm::vec3 GroundColor = glm::vec3(0.3f);
		float SunSize = 0.53f;                                // In degrees
		float Brightness = 1.0f;                              // Of the sky and its light, not of the sun

		// Physics decides about the color of the sunset, unless Sunset is above 0
		glm::vec3 SunsetColor = glm::vec3(1.0f, 0.42f, 0.1f);
		float Sunset = 0.0f;
		glm::vec3 NightColor = glm::vec3(0.004f, 0.008f, 0.022f);

		// The night (Chapter 58d). The moon is always opposite the sun
		float Stars = 0.5f;           // Amount
		float StarBrightness = 1.0f;
		float Twinkling = 0.5f;
		glm::vec3 MoonColor = glm::vec3(0.75f, 0.85f, 1.0f);
		float MoonBrightness = 1.0f;  // Of the moon and its light
		float MoonSize = 0.53f;       // In degrees
		float MoonPhase = 1.0f;       // How much of it is lit. 1: full moon

		bool operator==(const Atmosphere&) const = default;
	};

	// What happens to the finished picture (Chapters 39 to 41). Only works next to an Environment.
	// How bright the display is belongs to the user, so gamma is not here (Chapter 58b)
	struct PostProcessing
	{
		float Exposure = 1.0f;
		int ToneMapping = 3;  // ACES. The names are in ComponentRegistry.cpp
		float WhitePoint = 4.0f;

		float BloomThreshold = 1.5f;
		float BloomKnee = 0.5f;
		float BloomIntensity = 0.04f;  // 0: no bloom
		int BloomBlurPasses = 5;

		bool ColorGrading = false;
		float LUTContribution = 1.0f;
		float Saturation = 1.0f;
		float Contrast = 1.0f;
		float Brightness = 0.0f;
	};

	// Without data: it only matters whether an entity has it.
	// The renderer leaves out meshes and lights that are disabled, and everything below them
	struct Disabled {};

	// The name of an entity in files (Chapter 59). A handle is only valid while the program runs.
	// Only Scene and the functions in Prefab.h write it
	struct Identity
	{
		UUID ID;
		uint64_t Order = 0;  // Counts up. Random IDs say nothing about which entity was first
	};

	// The entity and everything below it are not saved, because code makes them (Chapter 59)
	struct Transient {};

	// Components from a file that this program does not know, by name and as JSON (Chapter 59).
	// They are kept, so that saving does not delete them
	struct UnknownComponents
	{
		std::map<std::string, std::string> Texts;
	};

	// The root of a copy of a prefab (Chapter 60). A scene file has a link instead of the whole branch
	struct PrefabCopy
	{
		std::shared_ptr<const Prefab> Source;  // What the copy was made from. The file can be newer
	};

	// An entity inside a copy, below the root. It comes from the prefab file and not from the scene file.
	// The root of a copy inside another copy has both components (Chapter 60b)
	struct PrefabPart
	{
		UUID InFile;  // Its ID in the prefab file
		entt::entity Copy = entt::null;  // The root of the copy. The parents do not tell which one it is (Chapter 60b)
	};

	// The next three keep what a scene file says about the parts of a prefab whose file is missing (Chapter 69d).
	// They are written back as they were, and have no effect until then

	// At the root of a copy: its entry in the scene file, or only its "Parts" if a prefab inside is missing
	struct KeptEntry
	{
		std::string Text;
		std::vector<std::shared_ptr<Material>> Materials;  // A number in the text is a place in this list
	};

	// Fields that point to a missing part, such as "Door.Lock". The field itself is entt::null
	struct KeptReferences
	{
		std::map<std::string, UUID> IDs;

		// "Door.Lock", or "Door.Locks.2" for an element of a list (Chapter 70d)
		static std::string GetKey(const std::string& component, const std::string& field, int element = -1)
		{
			return component + "." + field + (element < 0 ? "" : "." + std::to_string(element));
		}
		void Forget(const std::string& component, const std::string& field)  // With all its elements
		{
			const std::string key = GetKey(component, field);
			std::erase_if(IDs, [&](const auto& kept) { return kept.first == key || kept.first.starts_with(key + "."); });
		}
	};

	// The entity belongs below a missing part. Scene::SetParent() removes it
	struct KeptParent
	{
		UUID ID;
	};

	// The pink cube at a copy whose file is missing (Chapter 69d)
	struct MissingCube {};

	// Connects an entity with its parent and its children (Chapter 53).
	// Only Scene::SetParent() writes it, because each link has a counterpart in another entity
	struct Hierarchy
	{
		entt::entity Parent = entt::null;
		entt::entity FirstChild = entt::null;
		entt::entity LastChild = entt::null;
		entt::entity Previous = entt::null;  // The children of one parent form a list
		entt::entity Next = entt::null;
	};

	// For an object that moves in fixed steps (Chapter 63b). The picture shows it between its last two
	// places, so that it also moves in frames without a step. Only Scene writes the values
	struct SmoothMotion
	{
		Transform Previous;  // Before the last step
		Transform Current;   // After it
		bool IsValid = false;  // False: do not blend, show the Transform as it is
	};

	// Scene::UpdateWorldTransforms() writes the next two. Everybody else only reads them (Chapter 53)

	// Where the picture shows the entity in the world. With SmoothMotion, that is a little behind the
	// Transform, see Scene::ComputeWorldMatrix() (Chapter 63b). Transform says where it is relative to its parent
	struct WorldTransform
	{
		glm::mat4 Matrix = glm::mat4(1.0f);

		// What Matrix was computed from. If it is still the same, there is nothing to do
		Transform Local;
		entt::entity Parent = entt::null;

		glm::vec3 GetPosition() const { return glm::vec3(Matrix[3]); }
	};

	// The entity or one of its ancestors is Disabled. This is what the renderer asks for
	struct Inactive {};
}
