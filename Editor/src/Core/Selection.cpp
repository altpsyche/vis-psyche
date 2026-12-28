// Editor/src/Core/Selection.cpp

#include "Selection.h"

#include <VizEngine/Core/Components.h>

namespace Editor
{
	void Selection::Update(const VizEngine::Scene& scene)
	{
		m_Main = entt::null;
		if (m_IDs.empty()) return;

		// One way through all entities. Scene::Find() would go it again for each ID
		std::map<VizEngine::UUID, uint64_t> found;
		uint64_t last = 0;
		for (auto [entity, identity] : scene.GetRegistry().view<VizEngine::Identity>().each())
		{
			const auto id = m_IDs.find(identity.ID);
			if (id == m_IDs.end()) continue;
			found.insert(*id);
			if (m_Main == entt::null || id->second > last)
			{
				m_Main = entity;
				last = id->second;
			}
		}
		m_IDs = std::move(found);
	}

	std::vector<entt::entity> Selection::GetEntities(const VizEngine::Scene& scene) const
	{
		std::vector<entt::entity> result;
		for (auto [entity, identity] : scene.GetRegistry().view<VizEngine::Identity>().each())
		{
			if (Contains(identity.ID))
				result.push_back(entity);
		}
		return result;
	}

	std::vector<entt::entity> Selection::GetOutermost(const VizEngine::Scene& scene) const
	{
		std::vector<entt::entity> result;
		const auto visit = [&](const auto& self, entt::entity entity) -> void
		{
			const auto* identity = scene.GetRegistry().try_get<VizEngine::Identity>(entity);
			if (identity && Contains(identity->ID))
			{
				result.push_back(entity);
				return;
			}
			for (entt::entity child : scene.GetChildren(entity))
				self(self, child);
		};
		for (entt::entity root : scene.GetRoots())
			visit(visit, root);
		return result;
	}
}
