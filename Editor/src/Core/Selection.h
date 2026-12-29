// Editor/src/Core/Selection.h
// Chapter 69: Scene Hierarchy — which entities are selected.
// Chapter 72g: Materials — IsSame.

#pragma once

#include <VizEngine/Core/Scene.h>

#include <cstdint>
#include <map>
#include <vector>

namespace Editor
{
	/**
	 * Remembers IDs, not entities. After a new build of the game, the scene comes again with the same IDs
	 * and other entities (Chapter 67f), and the selection still fits.
	 */
	class Selection
	{
	public:
		void Clear() { m_IDs.clear(); }

		/** The entity that comes last is the main one, also if it was selected before. */
		void Add(const VizEngine::UUID& id) { m_IDs[id] = m_Next++; }
		void Remove(const VizEngine::UUID& id) { m_IDs.erase(id); }

		/** False if somebody has clicked in between, also on the same entity (Chapter 72g). */
		bool IsSame(const Selection& other) const { return m_IDs == other.m_IDs; }

		bool Contains(const VizEngine::UUID& id) const { return m_IDs.contains(id); }
		size_t GetCount() const { return m_IDs.size(); }

		/** Finds the entities and forgets IDs that are gone. Once per frame, and after loading. */
		void Update(const VizEngine::Scene& scene);

		/** As of the last Update(). entt::null if nothing is selected. */
		entt::entity GetMain() const { return m_Main; }

		std::vector<entt::entity> GetEntities(const VizEngine::Scene& scene) const;

		/**
		 * The selected entities in the order of the scene. Without those below another selected one,
		 * because they go wherever that one goes.
		 */
		std::vector<entt::entity> GetOutermost(const VizEngine::Scene& scene) const;

	private:
		std::map<VizEngine::UUID, uint64_t> m_IDs;  // With a number that says which one came later
		uint64_t m_Next = 0;
		entt::entity m_Main = entt::null;
	};
}
