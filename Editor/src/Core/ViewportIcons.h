// Editor/src/Core/ViewportIcons.h
// Chapter 71b: Viewport Helpers — which entities have an icon in the viewport.

#pragma once

#include <VizEngine/Core/Scene.h>

#include <set>
#include <string>
#include <vector>

namespace Editor
{
	struct IconOptions
	{
		bool Show = true;
		bool Lights = true;
		bool Cameras = true;
		bool Sky = true;    // Sun and sky
		bool Game = true;   // Components that bring an icon
		float Size = 32.0f;            // Pixels of the screen
		float HiddenOpacity = 0.3f;    // Behind other objects
	};

	struct EntityIcon
	{
		entt::entity Entity = entt::null;
		glm::vec3 Position;
		glm::vec3 Color;
		std::string Letter;  // See Icons.h
	};

	/**
	 * One icon for each entity at most, and only if it has a place in the world and is switched on.
	 * Call it after Scene::UpdateWorldTransforms().
	 * @param color Of all icons but the lights, which have their own
	 */
	std::vector<EntityIcon> ListIcons(const VizEngine::Scene& scene, const IconOptions& options, const glm::vec3& color,
		const entt::sparse_set& hidden);

	/** All letters that ListIcons() can use with the components that are registered now. */
	std::set<std::string> ListIconLetters();
}
