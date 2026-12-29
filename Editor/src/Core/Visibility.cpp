// Editor/src/Core/Visibility.cpp

#include "Visibility.h"

#include <VizEngine/Core/Components.h>
#include <VizEngine/Core/FieldFile.h>
#include <VizEngine/Core/Paths.h>

#include <algorithm>
#include <utility>

namespace Editor
{
	using VizEngine::Scene;
	using VizEngine::UUID;

	// One group of the file. A field cannot be a set of IDs, but a list of texts (Chapter 70d)
	struct SavedMarks
	{
		std::vector<std::string> Hidden;
		std::vector<std::string> Locked;
	};

	static void Describe(VizEngine::FieldFile& file, const std::string& path, SavedMarks& marks)
	{
		// The whole path, as for the place of the camera (Chapter 67c)
		file.AddGroup(VizEngine::Paths::ToUtf8(VizEngine::Paths::Resolve(path)), marks)
			.Field("Hidden", &SavedMarks::Hidden)
			.Field("Locked", &SavedMarks::Locked);
	}

	static std::set<UUID> ToIDs(const std::vector<std::string>& texts)
	{
		std::set<UUID> ids;
		for (const std::string& text : texts)
			if (const auto id = UUID::FromText(text))  // People can edit the file
				ids.insert(*id);
		return ids;
	}

	static std::vector<std::string> ToTexts(const std::set<UUID>& ids)
	{
		std::vector<std::string> texts;
		for (const UUID& id : ids)
			texts.push_back(id.ToText());
		return texts;
	}

	static void AddBranch(const Scene& scene, entt::entity entity, entt::sparse_set& entities)
	{
		if (entities.contains(entity)) return;  // With everything below it
		entities.push(entity);
		for (entt::entity child : scene.GetChildren(entity))
			AddBranch(scene, child, entities);
	}

	void Visibility::Load(const std::string& path)
	{
		m_IsIsolated = false;
		m_Path = path;
		SavedMarks saved;
		if (!path.empty())
		{
			VizEngine::FieldFile file(m_File);
			Describe(file, path, saved);
			file.Read();
		}
		Get(Mark::Hidden).IDs = ToIDs(saved.Hidden);
		Get(Mark::Locked).IDs = ToIDs(saved.Locked);
	}

	void Visibility::SetPath(const std::string& path)
	{
		if (path == m_Path) return;
		m_Path = path;
		Save();
	}

	// Chapter 72d
	void Visibility::Rename(const std::string& path, const std::string& newPath) const
	{
		SavedMarks saved;
		VizEngine::FieldFile before(m_File), after(m_File);
		Describe(before, path, saved);
		before.Read();
		if (saved.Hidden.empty() && saved.Locked.empty()) return;
		Describe(after, newPath, saved);
		after.Save();
	}

	// At each change, so a crash loses nothing
	void Visibility::Save() const
	{
		if (m_Path.empty()) return;
		SavedMarks saved{ ToTexts(m_IsIsolated ? m_Kept : Get(Mark::Hidden).IDs), ToTexts(Get(Mark::Locked).IDs) };
		VizEngine::FieldFile file(m_File);
		Describe(file, m_Path, saved);
		file.Save();
	}

	void Visibility::Update(const Scene& scene)
	{
		const auto identities = scene.GetRegistry().view<const VizEngine::Identity>();
		for (Marked& marked : m_Marks)
		{
			for (entt::sparse_set* entities : { &marked.Entities, &marked.Own, &marked.Above })
				entities->clear();
			if (marked.IDs.empty()) continue;
			for (auto [entity, identity] : identities.each())  // One way through all of them, as in Selection
			{
				if (!marked.IDs.contains(identity.ID)) continue;
				marked.Own.push(entity);
				AddBranch(scene, entity, marked.Entities);
				for (entt::entity above = scene.GetParent(entity); above != entt::null && !marked.Above.contains(above); above = scene.GetParent(above))
					marked.Above.push(above);
			}
		}
		m_OutsideEntities.clear();
		if (!m_IsIsolated) return;
		entt::sparse_set& hidden = Get(Mark::Hidden).Entities;
		for (auto [entity, identity] : identities.each())
		{
			if (!m_Outside.contains(identity.ID)) continue;
			m_OutsideEntities.push(entity);
			if (!hidden.contains(entity))
				hidden.push(entity);
		}
	}

	MarkState Visibility::GetState(Mark mark, entt::entity entity) const
	{
		const Marked& marked = Get(mark);
		if (marked.Own.contains(entity)) return MarkState::Own;
		if (mark == Mark::Hidden && m_OutsideEntities.contains(entity)) return MarkState::Outside;
		if (marked.Entities.contains(entity)) return MarkState::Above;
		return marked.Above.contains(entity) ? MarkState::Below : MarkState::None;
	}

	void Visibility::Switch(Mark mark, Scene& scene, const std::vector<entt::entity>& entities)
	{
		if (entities.empty()) return;
		if (mark == Mark::Hidden && m_IsIsolated && m_Outside.contains(scene.GetID(entities.front())))
		{
			entt::sparse_set shown;
			for (entt::entity entity : entities)
				AddBranch(scene, entity, shown);
			for (entt::entity entity : shown)
				m_Outside.erase(scene.GetID(entity));
			return;
		}
		std::set<UUID>& ids = Get(mark).IDs;
		const auto isMarked = [&](entt::entity entity) { return ids.contains(scene.GetID(entity)); };
		bool wasMarked = false;
		for (entt::entity entity = entities.front(); entity != entt::null; entity = scene.GetParent(entity))
			wasMarked |= isMarked(entity);

		for (entt::entity entity : entities)
		{
			if (!wasMarked)
				ids.insert(scene.GetID(entity));
			for (; wasMarked && entity != entt::null; entity = scene.GetParent(entity))
				ids.erase(scene.GetID(entity));
		}
		Save();
	}

	void Visibility::Clear(Mark mark)
	{
		if (mark == Mark::Hidden)
			m_IsIsolated = false;
		Get(mark).IDs.clear();
		Save();
	}

	void Visibility::Isolate(Scene& scene, const std::vector<entt::entity>& entities)
	{
		entt::sparse_set inside;
		for (entt::entity entity : entities)
			AddBranch(scene, entity, inside);
		m_Outside.clear();
		for (auto [entity, identity] : scene.GetRegistry().view<const VizEngine::Identity>().each())
			if (!inside.contains(entity))
				m_Outside.insert(identity.ID);

		std::set<UUID>& hidden = Get(Mark::Hidden).IDs;
		if (!m_IsIsolated)
			m_Kept = std::move(hidden);
		hidden.clear();  // Whoever wants to see only the lamp also wants to see its hidden parts
		m_IsIsolated = true;
	}

	void Visibility::StopIsolating()
	{
		if (!m_IsIsolated) return;
		m_IsIsolated = false;
		Get(Mark::Hidden).IDs = std::move(m_Kept);
	}
}
