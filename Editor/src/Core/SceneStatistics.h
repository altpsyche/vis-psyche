// Editor/src/Core/SceneStatistics.h
// Chapter 71c: Hiding and Locking — what a scene consists of, in numbers.

#pragma once

#include <VizEngine/Core/Scene.h>

#include <cstdint>
#include <string>
#include <vector>

namespace Editor
{
	/** Without what is switched off, except for the first and the last number. */
	struct SceneStatistics
	{
		size_t Entities = 0;
		size_t Objects = 0;    // With a mesh
		size_t Copies = 0;     // Of single objects that are drawn many times (Chapter 35)
		size_t Lights = 0;     // Without the sun
		size_t Cameras = 0;
		size_t Off = 0;        // With everything below them
	};

	SceneStatistics CountScene(const VizEngine::Scene& scene);

	/** Of these entities and everything below them. Nothing counts twice. */
	uint64_t CountTriangles(const VizEngine::Scene& scene, const std::vector<entt::entity>& entities);

	/** "1 234 567" is easier to read than "1234567". */
	std::string FormatCount(uint64_t count);
}
