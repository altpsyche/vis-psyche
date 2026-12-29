// Editor/src/Core/Visibility.h
// Chapter 71c: Hiding and Locking — what the viewport does not show, and what a click does not find.
// Chapter 72d: Changing Files — Rename.

#pragma once

#include <VizEngine/Core/Scene.h>

#include <entt/entity/sparse_set.hpp>

#include <array>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace Editor
{
	enum class Mark { Hidden, Locked };

	/** How a mark concerns an entity. */
	enum class MarkState
	{
		None,
		Own,
		Above,  // Something above it has the mark, so it counts here too
		Below,   // Only something below it has the mark
		Outside  // Of the branches that Isolate() shows
	};

	inline bool IsMarked(MarkState state) { return state != MarkState::None && state != MarkState::Below; }

	/**
	 * The user marks an entity, and everything below it follows. The scene does not know anything about it.
	 * Like the selection, it remembers IDs, because the entities are others after loading (Chapter 69).
	 */
	class Visibility
	{
	public:
		/** @param file Has the marks of all scenes */
		explicit Visibility(std::filesystem::path file) : m_File(std::move(file)) {}

		/** Another scene is open. @param path Empty: a new one, without marks. Nothing is saved for it */
		void Load(const std::string& path);
		/** After Save As. The marks stay, and belong to the new path too. */
		void SetPath(const std::string& path);
		/** Another scene than the open one got a new path (Chapter 72d). */
		void Rename(const std::string& path, const std::string& newPath) const;

		/** Once per frame, before anybody asks. */
		void Update(const VizEngine::Scene& scene);

		// As of the last Update()
		MarkState GetState(Mark mark, entt::entity entity) const;
		/** All entities with the mark, with their branches. During isolation, also everything outside of it. */
		const entt::sparse_set& GetEntities(Mark mark) const { return Get(mark).Entities; }

		/**
		 * If the first one has the mark, take it from all of them and from everything above them. Otherwise, mark them all.
		 * If the first one is outside of the isolated branches, all of them join in.
		 */
		void Switch(Mark mark, VizEngine::Scene& scene, const std::vector<entt::entity>& entities);
		/** For the hidden ones, isolation ends too. */
		void Clear(Mark mark);
		bool HasAny(Mark mark) const { return !Get(mark).IDs.empty() || (mark == Mark::Hidden && m_IsIsolated); }

		/**
		 * Show only these branches. Until StopIsolating(), all changes to the hidden entities are temporary.
		 * What comes into the scene later is visible.
		 */
		void Isolate(VizEngine::Scene& scene, const std::vector<entt::entity>& entities);
		void StopIsolating();
		bool IsIsolated() const { return m_IsIsolated; }

	private:
		struct Marked
		{
			std::set<VizEngine::UUID> IDs;
			entt::sparse_set Entities;
			entt::sparse_set Own;
			entt::sparse_set Above;  // Everything that has a marked entity below it
		};
		const Marked& Get(Mark mark) const { return m_Marks[static_cast<size_t>(mark)]; }
		Marked& Get(Mark mark) { return m_Marks[static_cast<size_t>(mark)]; }
		void Save() const;

		std::filesystem::path m_File;
		std::string m_Path;
		std::array<Marked, 2> m_Marks;

		bool m_IsIsolated = false;
		std::set<VizEngine::UUID> m_Outside;  // Of the isolated branches
		entt::sparse_set m_OutsideEntities;
		std::set<VizEngine::UUID> m_Kept;     // What was hidden before
	};
}
