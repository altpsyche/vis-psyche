// VizEngine/src/VizEngine/Core/Scene.h
// Chapter 15: Scene Management — Scene container for the objects of the scene.
// Chapter 51: ECS with EnTT — an entt::registry replaces the vector, handles replace indices.
// Chapter 52: Core Components — entities are built from small components. The scene has cameras.
// Chapter 53: Systems Architecture — parents and children, and the system for world transforms.
// Chapter 58: Component Registry — Duplicate.
// Chapter 59: Scene Files — entities have an ID and an order, and the scene knows its camera.
// Chapter 60: Prefabs — GetPrefabRoot, and Duplicate copies the link.
// Chapter 60b: Editing Prefabs — the same for copies inside of copies.
// Chapter 63b: Fixed Time Step — smooth motion between two fixed steps.
// Chapter 66: Behaviours — IsActive, and removing while a behaviour runs.
// Chapter 66b: Messages — the scene knows whether somebody can get one now.
// Chapter 66d: The Game as a Library — Renew.
// Chapter 69: Scene Hierarchy — Place, for the order of children and roots.
// Chapter 69d: Missing Prefabs — the camera can be in a prefab whose file is missing.
// Chapter 70d: Lists and Prefab References — SceneLink.

#pragma once

#include "VizEngine/Core.h"
#include "Components.h"
#include "Camera.h"
#include "Model.h"
#include "Transform.h"
#include <entt/entity/registry.hpp>
#include <deque>
#include <memory>
#include <string>
#include <vector>

namespace VizEngine
{
    // Another scene, as a field of a component (Chapter 70d). Empty: none. Nobody keeps it loaded
    struct SceneLink
    {
        std::string Path;  // For SceneRuntime::SwitchScene()
        bool operator==(const SceneLink&) const = default;
    };

    /**
     * Scene owns the entities of the scene and their components (Chapter 51).
     *
     * An entity is only a number. Its components decide what it is: a Transform and a MeshRenderer
     * make an object, a Transform and a PointLight make a lamp (Chapter 52).
     * An application can add components of its own.
     */
    class VizEngine_API Scene
    {
    public:
        Scene();
        ~Scene() = default;

        // Prevent copying
        Scene(const Scene&) = delete;
        Scene& operator=(const Scene&) = delete;

        // Allow moving
        Scene(Scene&&) noexcept = default;
        Scene& operator=(Scene&&) noexcept = default;

        // Create an entity that has only a Name. Add the components it needs (Chapter 52)
        entt::entity Create(const std::string& name);

        // Create an entity without components that has this ID, for loading (Chapter 59)
        entt::entity CreateWithID(const UUID& id);

        // Add an entity with a Transform and a MeshRenderer. The handle stays correct when other entities are removed
        entt::entity Add(std::shared_ptr<Mesh> mesh, const std::string& name = "Object");

        // Add a model with all its nodes, below one new entity (Chapter 53).
        // Returns that new entity. Move it to move the whole model
        entt::entity Add(const Model& model, const std::string& name);

        // Copy an entity and everything below it (Chapter 58). The copy has the same parent and place,
        // and uses the same meshes and materials. A reference to an entity inside the branch
        // points to the copy of that entity (Chapter 59). A copy of a prefab stays one, but a single part
        // of it becomes an entity of the scene (Chapter 60). Returns entt::null if the entity is already gone
        entt::entity Duplicate(entt::entity entity);

        // Remove an entity and everything below it (Chapter 53). Does nothing if it is already gone.
        // Its behaviours end first, while everything is still there. Called from inside a behaviour,
        // the entity stays until no behaviour runs any more (Chapter 66)
        void Remove(entt::entity entity) { RemoveLater({ entity }); }

        // The same for a single behaviour, such as RemoveBehaviour<Door>(entity) (Chapter 66)
        template <typename Class>
        void RemoveBehaviour(entt::entity entity) { RemoveLater({ entity, RemoveNow<Class> }); }

        void Clear();

        // After Clear(): also forget everything else that is in the registry, such as groups, context variables,
        // connected functions and the lists of the components. GetRegistry() stays the same object, and old handles
        // stay invalid. Afterwards, the scene needs ComponentRegistry::ConnectHooks() again (Chapter 66d)
        void Renew();

        // Switch an entity on or off by removing or adding Disabled (Chapter 52)
        void SetEnabled(entt::entity entity, bool enabled);
        bool IsEnabled(entt::entity entity) const { return !m_Registry.all_of<Disabled>(entity); }

        // Neither the entity nor a parent is switched off. Unlike Inactive, it is never one frame old (Chapter 66)
        bool IsActive(entt::entity entity) const;

        // Put an entity below another one, or detach it with entt::null (Chapter 53).
        // From then on its Transform is relative to the parent. Both need a Transform.
        // keepWorld true: the entity stays where it is, and its Transform changes.
        // keepWorld false: its Transform stays, and the entity moves.
        // Returns false if this is not possible, for example below one of its own children,
        // or for a part of a prefab copy that would leave the copy (Chapter 60)
        bool SetParent(entt::entity child, entt::entity parent, bool keepWorld = true);

        // SetParent(), and also the place among the children of the parent, or among the roots (Chapter 69).
        // before: the one that comes next, which must be there already. entt::null: the entity becomes the last one.
        // Without a Transform, an entity can only change its place among the roots.
        // Returns false if SetParent() does, or if an entity of the scene would come before a part
        // of a prefab copy, because no file could say that
        bool Place(entt::entity entity, entt::entity parent, entt::entity before, bool keepWorld = true);

        // The name of the entity in files (Chapter 59). It gets one now if it has none,
        // because somebody has created it directly in the registry
        UUID GetID(entt::entity entity);

        // The other way round. entt::null if there is no such entity. Looks at all of them
        entt::entity Find(const UUID& id) const;

        // All entities with an ID and without a parent, in the order in which they were created (Chapter 59)
        std::vector<entt::entity> GetRoots() const;

        // The entity through which the scene is seen. entt::null if there is none, or if it is gone (Chapter 59)
        entt::entity GetActiveCamera() const { return m_Registry.valid(m_ActiveCamera) ? m_ActiveCamera : entt::null; }
        void SetActiveCamera(entt::entity camera) { m_ActiveCamera = camera; m_MissingCamera = {}; }

        // The camera in the scene file, if it is in a prefab whose file is missing (Chapter 69d). All zero if there is none
        const UUID& GetMissingCamera() const { return m_MissingCamera; }
        void SetMissingCamera(const UUID& id) { m_MissingCamera = id; }

        // entt::null if the entity has no parent
        entt::entity GetParent(entt::entity entity) const;

        // The entities directly below this one, in the order in which they were attached
        std::vector<entt::entity> GetChildren(entt::entity entity) const;

        // The root of the prefab copy that the entity belongs to, which can be the entity itself (Chapter 60).
        // With copies inside of copies, it is the innermost one. See GetPrefabCopies() (Chapter 60b).
        // entt::null for an entity of the scene, also if it is below a copy
        entt::entity GetPrefabRoot(entt::entity entity) const;

        // True if ancestor is the parent of the entity, or the parent of its parent, and so on
        bool IsBelow(entt::entity entity, entt::entity ancestor) const;

        // All entities and their components, for views, get(), emplace() and so on
        entt::registry& GetRegistry() { return m_Registry; }
        const entt::registry& GetRegistry() const { return m_Registry; }

        // The camera that a Transform and a CameraLens describe, for this frame (Chapter 52).
        // It follows the parents of the entity (Chapter 53), so call UpdateWorldTransforms() before.
        // Without a WorldTransform or a CameraLens it is a default camera
        Camera GetCamera(entt::entity entity, float aspectRatio) const;

        // Compute WorldTransform and Inactive for all entities (Chapter 53). Call it once per frame,
        // after everything that changes a Transform and before everything that draws.
        // stepFraction: where the picture is between the last two fixed steps, for entities with
        // SmoothMotion. 1 shows the last one (Chapter 63b)
        void UpdateWorldTransforms(float stepFraction = 1.0f);

        // Call these two at the start and at the end of OnFixedUpdate(). They remember where the
        // entities with SmoothMotion have been (Chapter 63b)
        void BeginStep();
        void EndStep();

        // Show the entity at its new place at once. For jumps inside a fixed step (Chapter 63b)
        void SkipSmoothing(entt::entity entity);

        // The world matrix of the Transforms as they are now. A fixed step needs this one, because
        // WorldTransform belongs to the last picture (public since Chapter 63b)
        glm::mat4 ComputeWorldMatrix(entt::entity entity) const;

        // =========================================================================
        // Behaviours, for the engine (Chapter 66)
        // =========================================================================

        // As long as one of these exists, nothing is removed, only noted.
        // With isEnding, a message starts nobody (Chapter 66b)
        class HoldRemovals
        {
        public:
            explicit HoldRemovals(Scene& scene, bool isEnding = false) : m_Scene(scene), m_IsEnding(isEnding)
            {
                m_Scene.m_Holds++;
                m_Scene.m_Endings += m_IsEnding;
            }
            ~HoldRemovals()
            {
                m_Scene.m_Holds--;
                m_Scene.m_Endings -= m_IsEnding;
            }

            HoldRemovals(const HoldRemovals&) = delete;
            HoldRemovals& operator=(const HoldRemovals&) = delete;

        private:
            Scene& m_Scene;
            bool m_IsEnding;
        };

        // Remove what behaviours have asked for
        void RemoveWaiting();

        // End the behaviours of these entities, or of all. An exception comes out only after the last one.
        // restart true: they start again at the next possible point.
        // Returns false if there was nothing to end
        bool EndBehaviours(const std::vector<entt::entity>& entities, bool restart = false);
        void EndBehaviours();

        // Messages (Chapter 66b). SceneRuntime::SetRunning() is the function for everybody else
        void SetRunning(bool running) { m_IsRunning = running; }
        bool IsRunning() const { return m_IsRunning; }
        bool TakesMessages() const { return m_IsRunning && !m_IsClearing; }
        bool CanStart() const { return m_Endings == 0; }  // Else a behaviour that has just ended would start again

        template <typename Class>
        static void EndNow(entt::registry& registry, entt::entity entity) { registry.get<Class>(entity).End(); }

        template <typename Class>
        static void RemoveNow(entt::registry& registry, entt::entity entity)
        {
            if (!registry.all_of<Class>(entity)) return;
            EndNow<Class>(registry, entity);
            registry.remove<Class>(entity);
        }

    private:
        void ConnectOwnHooks();

        struct Removal
        {
            entt::entity Entity;
            void (*Remove)(entt::registry& registry, entt::entity entity) = nullptr;  // nullptr: the whole entity
        };
        void RemoveLater(const Removal& removal);

        // The entity and everything below it. Parents come before their children
        std::vector<entt::entity> GetBranch(entt::entity entity) const;

        entt::registry m_Registry;
        entt::entity m_ActiveCamera = entt::null;
        UUID m_MissingCamera;  // Chapter 69d
        uint64_t m_NextOrder = 0;
        std::deque<Removal> m_Waiting;
        int m_Holds = 0;
        int m_Endings = 0;
        bool m_IsClearing = false;
        bool m_IsRunning = true;
    };

}  // namespace VizEngine
