// VizEngine/src/VizEngine/Core/Scene.cpp

#include "Scene.h"
#include "Behaviour.h"
#include "ComponentRegistry.h"
#include "JsonFiles.h"
#include "Prefab.h"
#include "gtc/quaternion.hpp"
#include <algorithm>
#include <cmath>
#include <exception>
#include <map>
#include <utility>

namespace VizEngine
{
    // Take an entity out of the list of its parent
    static void Unlink(entt::registry& registry, entt::entity entity)
    {
        auto& links = registry.get<Hierarchy>(entity);
        if (links.Parent == entt::null) return;

        auto& parent = registry.get<Hierarchy>(links.Parent);
        if (links.Previous != entt::null)
            registry.get<Hierarchy>(links.Previous).Next = links.Next;
        else
            parent.FirstChild = links.Next;

        if (links.Next != entt::null)
            registry.get<Hierarchy>(links.Next).Previous = links.Previous;
        else
            parent.LastChild = links.Previous;

        links.Parent = links.Previous = links.Next = entt::null;
    }

    // Put an entity without a parent into the list of the children. before entt::null: at the end (Chapter 69)
    static void Link(entt::registry& registry, entt::entity entity, entt::entity parent, entt::entity before)
    {
        auto& parentLinks = registry.get_or_emplace<Hierarchy>(parent);
        auto& links = registry.get_or_emplace<Hierarchy>(entity);

        links.Parent = parent;
        links.Next = before;
        links.Previous = before != entt::null ? registry.get<Hierarchy>(before).Previous : parentLinks.LastChild;

        if (links.Previous != entt::null)
            registry.get<Hierarchy>(links.Previous).Next = entity;
        else
            parentLinks.FirstChild = entity;

        if (before != entt::null)
            registry.get<Hierarchy>(before).Previous = entity;
        else
            parentLinks.LastChild = entity;
    }

    // EnTT calls this before a Hierarchy goes away, also when somebody destroys the entity
    // through the registry. No other entity may keep a link to it
    static void OnHierarchyDestroyed(entt::registry& registry, entt::entity entity)
    {
        Unlink(registry, entity);
        while (registry.get<Hierarchy>(entity).FirstChild != entt::null)
            Unlink(registry, registry.get<Hierarchy>(entity).FirstChild);
    }

    // Without a Transform, an entity has no place in the world and no place in a hierarchy
    static void OnTransformDestroyed(entt::registry& registry, entt::entity entity)
    {
        registry.remove<WorldTransform, Hierarchy>(entity);
    }

    Scene::Scene() { ConnectOwnHooks(); }

    void Scene::ConnectOwnHooks()
    {
        // Free functions, not members: a member would still point to the old scene after a move
        m_Registry.on_destroy<Hierarchy>().connect<&OnHierarchyDestroyed>();
        m_Registry.on_destroy<Transform>().connect<&OnTransformDestroyed>();
    }

    entt::entity Scene::Create(const std::string& name)
    {
        const entt::entity entity = CreateWithID(UUID::Create());
        m_Registry.emplace<Name>(entity, name);
        return entity;
    }

    entt::entity Scene::CreateWithID(const UUID& id)
    {
        const entt::entity entity = m_Registry.create();
        m_Registry.emplace<Identity>(entity, id, m_NextOrder++);
        return entity;
    }

    entt::entity Scene::Add(std::shared_ptr<Mesh> mesh, const std::string& name)
    {
        const entt::entity entity = Create(name);
        m_Registry.emplace<Transform>(entity);
        m_Registry.emplace<MeshRenderer>(entity, mesh);
        return entity;
    }

    entt::entity Scene::Add(const Model& model, const std::string& name)
    {
        const entt::entity root = Create(name);
        m_Registry.emplace<Transform>(root);

        // First all entities, then the links: a node can come before its parent in the file
        const auto& nodes = model.GetNodes();
        std::vector<entt::entity> entities;
        for (const Model::Node& node : nodes)
        {
            const entt::entity entity = Create(node.Name);
            m_Registry.emplace<Transform>(entity, node.Local);
            entities.push_back(entity);
        }

        for (size_t i = 0; i < nodes.size(); i++)
        {
            // The numbers of a node are relative to its parent already, so they stay as they are.
            // SetParent() refuses a circle, which only a broken file has. Such a node goes below the root
            const int parent = nodes[i].Parent;
            if (parent < 0 || !SetParent(entities[i], entities[parent], false))
                SetParent(entities[i], root, false);

            // An entity has one mesh, so further meshes of a node need entities of their own
            for (size_t k = 0; k < nodes[i].MeshCount; k++)
            {
                entt::entity entity = entities[i];
                if (k > 0)
                {
                    entity = Create(nodes[i].Name + " " + std::to_string(k + 1));
                    m_Registry.emplace<Transform>(entity);
                    SetParent(entity, entities[i], false);
                }

                const size_t mesh = nodes[i].FirstMesh + k;
                m_Registry.emplace<MeshRenderer>(entity, model.GetMeshes()[mesh], model.GetMaterialForMesh(mesh));
            }
        }
        return root;
    }

    entt::entity Scene::Duplicate(entt::entity entity)
    {
        if (!m_Registry.valid(entity)) return entt::null;

        std::map<entt::entity, entt::entity> copies;
        for (entt::entity original : GetBranch(entity))
        {
            ComponentRegistry::WarnAboutUnknown(m_Registry, original);
            // A part of a copied prefab has the ID that fits the new root (Chapter 60).
            // Parents come first, so the root is ready
            PrefabPart part;
            if (const auto* link = m_Registry.try_get<PrefabPart>(original); link && copies.contains(link->Copy))
            {
                part = *link;
                part.Copy = copies[link->Copy];
            }
            const bool isPart = part.Copy != entt::null;

            const entt::entity copy = CreateWithID(isPart ? GetPartID(m_Registry, part) : UUID::Create());
            for (const ComponentType& type : ComponentRegistry::GetAll())
            {
                if (type.Has(m_Registry, original))
                    type.Copy(m_Registry, original, m_Registry, copy);
            }

            // Parents come first, so theirs is ready. Only the parent of the whole branch has no copy
            const entt::entity parent = GetParent(original);
            const auto parentCopy = copies.find(parent);
            if (parent != entt::null)
                SetParent(copy, parentCopy != copies.end() ? parentCopy->second : parent, false);
            copies[original] = copy;

            // After SetParent(), which does not let a part go to another copy
            if (isPart)
                m_Registry.emplace<PrefabPart>(copy, part);
            if (m_Registry.all_of<PrefabCopy>(original))
                m_Registry.emplace<PrefabCopy>(copy, PrefabCopy(m_Registry.get<PrefabCopy>(original)));
        }

        // Now every copy exists, so references inside the branch can move to them (Chapter 59)
        for (const auto& [original, copy] : copies)
        {
            for (const ComponentType& type : ComponentRegistry::GetAll())
            {
                void* component = type.Find(m_Registry, copy);
                if (!component) continue;
                for (const ComponentField& field : type.Fields)
                {
                    const FieldValue value = field.Get(component);
                    ForEachValue<entt::entity>(value, [&](entt::entity& reference, int)  // Also in a list (Chapter 70d)
                    {
                        const auto target = copies.find(reference);
                        if (target != copies.end()) reference = target->second;
                    });
                }
            }
        }
        return copies[entity];
    }

    // =========================================================================
    // Removing (Chapter 66)
    // =========================================================================

    void Scene::RemoveLater(const Removal& removal)
    {
        m_Waiting.push_back(removal);
        RemoveWaiting();
    }

    void Scene::RemoveWaiting()
    {
        // OnDestroy() can add to the list, so not a loop over it
        while (m_Holds == 0 && !m_Waiting.empty())
        {
            const Removal next = m_Waiting.front();
            m_Waiting.pop_front();
            if (!m_Registry.valid(next.Entity)) continue;

            if (next.Remove)
            {
                next.Remove(m_Registry, next.Entity);
                continue;
            }
            // OnDestroy() can also put another entity into the branch
            while (EndBehaviours(GetBranch(next.Entity))) {}
            for (entt::entity each : GetBranch(next.Entity))
                m_Registry.destroy(each);
        }
    }

    bool Scene::EndBehaviours(const std::vector<entt::entity>& entities, bool restart)
    {
        bool hasEnded = false;
        std::exception_ptr error;
        for (entt::entity entity : entities)
        {
            for (const ComponentType& type : ComponentRegistry::GetAll())
            {
                Behaviour* behaviour = type.FindBehaviour ? type.FindBehaviour(m_Registry, entity) : nullptr;
                if (!behaviour) continue;
                try
                {
                    hasEnded |= behaviour->End(restart);
                }
                catch (...)
                {
                    if (!error) error = std::current_exception();  // The others have to end too
                }
            }
        }
        if (error) std::rethrow_exception(error);
        return hasEnded;
    }

    void Scene::EndBehaviours()
    {
        // Until the end, also after an exception. Who gets a message would depend on the order (Chapter 66b)
        struct Clearing { bool& Flag; ~Clearing() { Flag = false; } } clearing{ m_IsClearing = true };
        const auto all = m_Registry.view<entt::entity>();
        EndBehaviours({ all.begin(), all.end() });
    }

    bool Scene::IsActive(entt::entity entity) const
    {
        for (; entity != entt::null; entity = GetParent(entity))
        {
            if (!IsEnabled(entity)) return false;
        }
        return true;
    }

    void Scene::SetEnabled(entt::entity entity, bool enabled)
    {
        // Both calls are fine if the entity is already in that state. emplace() would not be
        if (enabled)
            m_Registry.remove<Disabled>(entity);
        else
            m_Registry.emplace_or_replace<Disabled>(entity);
    }

    bool Scene::SetParent(entt::entity child, entt::entity parent, bool keepWorld)
    {
        if (!m_Registry.valid(child) || !m_Registry.all_of<Transform>(child)) return false;
        if (parent != entt::null)
        {
            if (!m_Registry.valid(parent) || !m_Registry.all_of<Transform>(parent)) return false;
            if (parent == child || IsBelow(parent, child)) return false;  // This would be a circle
        }
        if (parent != entt::null) m_Registry.remove<KeptParent>(child);  // It has another one now (Chapter 69d)
        if (parent == GetParent(child)) return true;

        // The next loading would bring the part back, and then it would exist twice (Chapter 60).
        // Below a copy that is inside its own copy is fine (Chapter 60b)
        if (const auto* part = m_Registry.try_get<PrefabPart>(child))
        {
            const std::vector<entt::entity> copies = GetPrefabCopies(*this, parent);
            if (std::find(copies.begin(), copies.end(), part->Copy) == copies.end()) return false;
        }

        const glm::mat4 world = ComputeWorldMatrix(child);

        if (m_Registry.all_of<Hierarchy>(child))
            Unlink(m_Registry, child);

        glm::mat4 parentWorld(1.0f);
        if (parent != entt::null)
        {
            parentWorld = ComputeWorldMatrix(parent);
            Link(m_Registry, child, parent, entt::null);
        }

        // world = parentWorld * local. A parent with a scale of 0 has no inverse
        if (keepWorld && glm::determinant(parentWorld) != 0.0f)
            m_Registry.get<Transform>(child) = Transform::FromMatrix(glm::inverse(parentWorld) * world);
        SkipSmoothing(child);  // The old places were relative to the old parent (Chapter 63b)
        return true;
    }

    bool Scene::Place(entt::entity entity, entt::entity parent, entt::entity before, bool keepWorld)
    {
        if (!m_Registry.valid(entity)) return false;
        if (before != entt::null)
        {
            if (!m_Registry.valid(before) || before == entity || GetParent(before) != parent) return false;
            if (m_Registry.all_of<PrefabPart>(before) && !m_Registry.all_of<PrefabPart>(entity)) return false;
        }

        // SetParent() refuses an entity without a Transform, even if nothing changes
        if (GetParent(entity) != parent && !SetParent(entity, parent, keepWorld)) return false;

        if (parent != entt::null)
        {
            Unlink(m_Registry, entity);
            Link(m_Registry, entity, parent, before);
            return true;
        }

        // The roots have no list, only numbers. They exchange those that they have, so the others keep their order
        GetID(entity);
        if (before != entt::null)
            GetID(before);
        std::vector<entt::entity> roots = GetRoots();
        std::vector<uint64_t> orders;
        for (entt::entity root : roots)
            orders.push_back(m_Registry.get<Identity>(root).Order);

        roots.erase(std::find(roots.begin(), roots.end(), entity));
        roots.insert(std::find(roots.begin(), roots.end(), before), entity);  // The end, if there is no "before"
        for (size_t i = 0; i < roots.size(); i++)
            m_Registry.get<Identity>(roots[i]).Order = orders[i];
        return true;
    }

    UUID Scene::GetID(entt::entity entity)
    {
        if (!m_Registry.all_of<Identity>(entity))
            m_Registry.emplace<Identity>(entity, UUID::Create(), m_NextOrder++);
        return m_Registry.get<Identity>(entity).ID;
    }

    entt::entity Scene::Find(const UUID& id) const
    {
        for (auto [entity, identity] : m_Registry.view<Identity>().each())
        {
            if (identity.ID == id) return entity;
        }
        return entt::null;
    }

    std::vector<entt::entity> Scene::GetRoots() const
    {
        std::vector<std::pair<uint64_t, entt::entity>> sorted;
        for (auto [entity, identity] : m_Registry.view<Identity>().each())
        {
            if (GetParent(entity) == entt::null) sorted.push_back({ identity.Order, entity });
        }
        std::sort(sorted.begin(), sorted.end());

        std::vector<entt::entity> roots;
        for (const auto& [order, entity] : sorted)
            roots.push_back(entity);
        return roots;
    }

    entt::entity Scene::GetParent(entt::entity entity) const
    {
        const auto* links = m_Registry.try_get<Hierarchy>(entity);
        return links ? links->Parent : entt::null;
    }

    std::vector<entt::entity> Scene::GetChildren(entt::entity entity) const
    {
        std::vector<entt::entity> children;
        if (const auto* links = m_Registry.try_get<Hierarchy>(entity))
        {
            for (entt::entity child = links->FirstChild; child != entt::null;
                child = m_Registry.get<Hierarchy>(child).Next)
            {
                children.push_back(child);
            }
        }
        return children;
    }

    entt::entity Scene::GetPrefabRoot(entt::entity entity) const
    {
        if (entity == entt::null || m_Registry.all_of<PrefabCopy>(entity)) return entity;
        const auto* part = m_Registry.try_get<PrefabPart>(entity);
        return part && m_Registry.valid(part->Copy) ? part->Copy : entt::null;
    }

    bool Scene::IsBelow(entt::entity entity, entt::entity ancestor) const
    {
        for (entity = GetParent(entity); entity != entt::null; entity = GetParent(entity))
        {
            if (entity == ancestor) return true;
        }
        return false;
    }

    void Scene::BeginStep()
    {
        for (auto [entity, transform, motion] : m_Registry.view<Transform, SmoothMotion>().each())
        {
            motion.Previous = transform;
            motion.IsValid = true;
        }
    }

    void Scene::EndStep()
    {
        for (auto [entity, transform, motion] : m_Registry.view<Transform, SmoothMotion>().each())
            motion.Current = transform;
    }

    void Scene::SkipSmoothing(entt::entity entity)
    {
        if (auto* motion = m_Registry.try_get<SmoothMotion>(entity))
            motion->IsValid = false;
    }

    static glm::quat GetRotation(const Transform& transform)
    {
        // Through the matrix, so that the angles have the order of our Transform. Without scale
        return glm::quat_cast(glm::mat3(Transform(glm::vec3(0.0f), transform.Rotation).GetModelMatrix()));
    }

    // Where the picture shows an entity between its last two steps (Chapter 63b)
    static Transform Blend(const SmoothMotion& motion, const Transform& now, float fraction)
    {
        Transform result = now;
        if (!motion.IsValid) return result;

        // Only what the step has changed, and nobody else after it. mix() of two equal numbers can be
        // a little off, and then an object at rest would be calculated again in each frame
        const auto isMoving = [&](glm::vec3 Transform::* field)
        {
            return motion.Previous.*field != motion.Current.*field && now.*field == motion.Current.*field;
        };
        if (isMoving(&Transform::Position))
            result.Position = glm::mix(motion.Previous.Position, now.Position, fraction);
        if (isMoving(&Transform::Scale))
            result.Scale = glm::mix(motion.Previous.Scale, now.Scale, fraction);
        if (isMoving(&Transform::Rotation))
        {
            // The same rotation can have different angles, so they cannot be mixed
            const glm::quat rotation = glm::slerp(GetRotation(motion.Previous), GetRotation(now), fraction);
            result.Rotation = Transform::FromMatrix(glm::mat4_cast(rotation)).Rotation;
        }
        return result;
    }

    void Scene::UpdateWorldTransforms(float stepFraction)
    {
        // Inactive: every entity that is disabled, and everything below it
        m_Registry.clear<Inactive>();
        for (entt::entity disabled : m_Registry.view<Disabled>())
        {
            if (m_Registry.all_of<Inactive>(disabled)) continue;  // Below one that is already done
            for (entt::entity entity : GetBranch(disabled))
                m_Registry.emplace_or_replace<Inactive>(entity);
        }

        // Start with the entities that have no parent, and go down from each. A child needs the
        // matrix of its parent, so the parent is always first
        struct Visit { entt::entity Entity; bool ParentChanged; };
        std::vector<Visit> open;
        for (entt::entity root : m_Registry.view<Transform>())
        {
            if (GetParent(root) != entt::null) continue;

            open.push_back({ root, false });
            while (!open.empty())
            {
                const auto [entity, parentChanged] = open.back();
                open.pop_back();

                Transform local = m_Registry.get<Transform>(entity);
                const auto* motion = m_Registry.try_get<SmoothMotion>(entity);
                if (motion && stepFraction < 1.0f)
                    local = Blend(*motion, local, stepFraction);  // Chapter 63b
                const auto* links = m_Registry.try_get<Hierarchy>(entity);
                const entt::entity parent = links ? links->Parent : entt::null;

                const bool isNew = !m_Registry.all_of<WorldTransform>(entity);
                auto& world = m_Registry.get_or_emplace<WorldTransform>(entity);

                // Most objects do not move. Comparing is much cheaper than computing the matrix
                const bool changed = isNew || parentChanged || world.Parent != parent || world.Local != local;
                if (changed)
                {
                    world.Local = local;
                    world.Parent = parent;
                    world.Matrix = local.GetModelMatrix();
                    if (parent != entt::null)
                        world.Matrix = m_Registry.get<WorldTransform>(parent).Matrix * world.Matrix;
                }

                if (!links) continue;
                for (entt::entity child = links->FirstChild; child != entt::null;
                    child = m_Registry.get<Hierarchy>(child).Next)
                {
                    open.push_back({ child, changed });
                }
            }
        }
    }

    glm::mat4 Scene::ComputeWorldMatrix(entt::entity entity) const
    {
        glm::mat4 world(1.0f);
        for (; entity != entt::null; entity = GetParent(entity))
            world = m_Registry.get<Transform>(entity).GetModelMatrix() * world;
        return world;
    }

    std::vector<entt::entity> Scene::GetBranch(entt::entity entity) const
    {
        std::vector<entt::entity> branch = { entity };
        for (size_t i = 0; i < branch.size(); i++)  // Grows while we walk through it
        {
            const std::vector<entt::entity> children = GetChildren(branch[i]);
            branch.insert(branch.end(), children.begin(), children.end());
        }
        return branch;
    }

    Camera Scene::GetCamera(entt::entity entity, float aspectRatio) const
    {
        // A minimized window has the size 0x0, which gives no usable ratio
        if (!std::isfinite(aspectRatio) || aspectRatio <= 0.0f)
            aspectRatio = 1.0f;

        if (!m_Registry.valid(entity) || !m_Registry.all_of<WorldTransform, CameraLens>(entity))
            return Camera(45.0f, aspectRatio);

        const auto& lens = m_Registry.get<CameraLens>(entity);

        Camera camera(lens.FOV, aspectRatio, lens.NearPlane, lens.FarPlane);
        camera.SetWorldMatrix(m_Registry.get<WorldTransform>(entity).Matrix);
        return camera;
    }

    void Scene::Clear()
    {
        EndBehaviours();  // While everything is still there (Chapter 66)
        m_Waiting.clear();

        // Not m_Registry = {}: a new registry would count from the start, and old handles would seem valid again
        m_Registry.clear();
        SetActiveCamera(entt::null);
    }

    void Scene::Renew()
    {
        // Only the list of the entities stays, because it knows which handles are used up
        entt::registry registry;
        registry.storage<entt::entity>().swap(m_Registry.storage<entt::entity>());
        registry.on_construct<entt::entity>().disconnect();
        registry.on_destroy<entt::entity>().disconnect();

        // In this order: each list has a pointer to its registry, and swap() of two lists exchanges these too.
        // Only swap() of the registries sets all pointers again
        m_Registry.swap(registry);
        m_Registry.clear();  // Clear() has left entities if a function has thrown
        ConnectOwnHooks();
    }

}  // namespace VizEngine
