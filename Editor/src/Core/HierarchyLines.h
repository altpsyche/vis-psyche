// Editor/src/Core/HierarchyLines.h
// Chapter 69: Scene Hierarchy — the tree of the scene as a list of lines.
// Chapter 71b: Viewport Helpers — the icon of a component.

#pragma once

#include <VizEngine/Core/Scene.h>

#include <set>
#include <string>
#include <vector>

namespace Editor
{
	enum class EntityKind { Empty, Prefab, Camera, Sun, Light, Sky, Mesh, Other };

	/** What an entity is mainly. An object can be a mesh and a light, but it has only one icon. */
	EntityKind GetKind(const VizEngine::Scene& scene, entt::entity entity);

	/** The same as a word. For Other, it is the name of a component, such as "Door". */
	std::string GetKindName(const VizEngine::Scene& scene, entt::entity entity);

	/** The icon that a component of the game brings (Chapter 71b). nullptr if none does. */
	const char* FindGameIcon(const VizEngine::Scene& scene, entt::entity entity);

	/** "(no name)" if it has none, because a file can leave it out (Chapter 59). */
	std::string GetName(const VizEngine::Scene& scene, entt::entity entity);

	/** All entities below this one. */
	int CountBelow(const VizEngine::Scene& scene, entt::entity entity);

	enum class LineOrder { Scene, Name, Kind };

	/** What the tree lists, and in which order. */
	struct LineOptions
	{
		int Order = 0;  // LineOrder, as a list in the preferences needs it
		bool ShowParts = true;
		bool ShowDisabled = true;
		bool ShowTransient = true;
	};

	struct HierarchyLine
	{
		entt::entity Entity = entt::null;
		VizEngine::UUID ID;
		int Depth = 0;
		bool HasChildren = false;  // That the tree would show
		bool IsOpen = false;
		bool IsMatch = true;       // False: only here because the search has found something below it
	};

	/**
	 * From the top to the bottom of the tree, without what is in a closed branch.
	 * @param open The IDs of the open branches
	 * @param search Words that all have to be in the name, the kind or the components. Empty: no search.
	 * A search opens each branch in which it finds something
	 */
	std::vector<HierarchyLine> ListLines(VizEngine::Scene& scene, const LineOptions& options,
		const std::set<VizEngine::UUID>& open, const std::string& search);

	/** Open everything above the entity, so that it gets a line. */
	void OpenTo(VizEngine::Scene& scene, entt::entity entity, std::set<VizEngine::UUID>& open);

	/** Open or close the entity and everything below it. */
	void OpenBranch(VizEngine::Scene& scene, entt::entity entity, std::set<VizEngine::UUID>& open, bool isOpen);
}
