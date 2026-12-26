// VizEngine/src/VizEngine/Core/ComponentRegistry.h
// Chapter 58: Component Registry — what each type of component is called and which fields it has.
// Chapter 58b: Environment — fields for a sky, a color and a choice from a list.
// Chapter 59: Scene Files — a field that points to another entity.
// Chapter 65: Scene Runtime — a function for removed components.

#pragma once

#include "VizEngine/Core.h"
#include "glm.hpp"
#include <entt/core/type_info.hpp>
#include <entt/entity/registry.hpp>
#include <deque>
#include <functional>
#include <memory>
#include <string>
#include <type_traits>
#include <variant>
#include <vector>

namespace VizEngine
{
	class Mesh;
	struct Material;
	class Sky;

	// Points to one field of one component. These are the types that a field can have
	using FieldValue = std::variant<float*, int*, bool*, std::string*, glm::vec3*,
		std::shared_ptr<Mesh>*, std::shared_ptr<Material>*, std::shared_ptr<Sky>*, entt::entity*>;

	// Limits for the mouse in the inspector. Code and files can set other values
	struct FieldRange
	{
		float Min = 0.0f;
		float Max = 0.0f;     // Both 0: no limits
		float Speed = 0.1f;   // Change per pixel, for fields without a slider
	};

	struct ComponentField
	{
		std::string Name;     // In the inspector and in files
		std::function<FieldValue(void* component)> Get;
		FieldRange Range;
		bool Degrees = false; // Radians in memory, degrees for people
		bool Hidden = false;  // Not in the inspector, but copied and saved
		bool Color = false;   // From 0 to 1, with a color picker (Chapter 58b)
		std::vector<std::string> Choices = {};  // Names for the values 0, 1, 2... of an int (Chapter 58b)
	};

	/**
	 * Describes one type of component. The functions know the type, their callers do not have to.
	 */
	struct ComponentType
	{
		std::string Name;
		entt::id_type ID = 0;  // The number that EnTT gives to the type
		std::vector<ComponentField> Fields;

		bool InInspector = true;
		bool Removable = true;
		bool Saved = true;

		bool (*Has)(const entt::registry& registry, entt::entity entity) = nullptr;
		// For ComponentField::Get. nullptr if the entity has no such component, or if the type has no data
		void* (*Find)(entt::registry& registry, entt::entity entity) = nullptr;
		void (*Add)(entt::registry& registry, entt::entity entity) = nullptr;
		void (*Remove)(entt::registry& registry, entt::entity entity) = nullptr;
		// The registries can be the same one, or those of two scenes
		void (*Copy)(const entt::registry& from, entt::entity source, entt::registry& to, entt::entity target) = nullptr;
		void (*ConnectHook)(entt::registry& registry) = nullptr;  // Only with OnRemoved() (Chapter 65)
	};

	/**
	 * What Register() returns. Each function adds to the description and returns the builder again.
	 */
	template <typename Component>
	class ComponentBuilder
	{
	public:
		explicit ComponentBuilder(ComponentType& type) : m_Type(type) {}

		template <typename Value>
		ComponentBuilder& Field(const std::string& name, Value Component::* member, const FieldRange& range = {})
		{
			// The compiler knows the type here. Later there is only a void*
			auto get = [member](void* component) { return FieldValue(&(static_cast<Component*>(component)->*member)); };
			m_Type.Fields.push_back({ name, get, range });
			return *this;
		}

		// An angle in radians. People see and write degrees
		ComponentBuilder& Degrees(const std::string& name, glm::vec3 Component::* member)
		{
			Field(name, member, { 0.0f, 0.0f, 1.0f });
			m_Type.Fields.back().Degrees = true;
			return *this;
		}

		// A color from 0 to 1. The picker cannot set brighter ones (Chapter 58b)
		ComponentBuilder& Color(const std::string& name, glm::vec3 Component::* member)
		{
			Field(name, member);
			m_Type.Fields.back().Color = true;
			return *this;
		}

		// A number that stands for one of these names. Files contain the name (Chapter 58b)
		ComponentBuilder& Choice(const std::string& name, int Component::* member, const std::vector<std::string>& choices)
		{
			Field(name, member);
			m_Type.Fields.back().Choices = choices;
			return *this;
		}

		// State that only a system changes. A copy without it would be wrong
		template <typename Value>
		ComponentBuilder& Hidden(const std::string& name, Value Component::* member)
		{
			Field(name, member);
			m_Type.Fields.back().Hidden = true;
			return *this;
		}

		// A function that EnTT calls before a component of this type goes, also with its whole entity (Chapter 65)
		template <void (*Function)(entt::registry&, entt::entity)>
		ComponentBuilder& OnRemoved()
		{
			m_Type.ConnectHook = [](entt::registry& registry)
			{
				registry.on_destroy<Component>().template connect<Function>();
			};
			return *this;
		}

		ComponentBuilder& NotInInspector() { m_Type.InInspector = false; return *this; }
		ComponentBuilder& NotRemovable() { m_Type.Removable = false; return *this; }
		ComponentBuilder& NotSaved() { m_Type.Saved = false; return *this; }

	private:
		ComponentType& m_Type;
	};

	/**
	 * All types of components that the program knows, those of the engine and those of the application.
	 * Whoever wants to show, copy or save any component goes through this list.
	 */
	class VizEngine_API ComponentRegistry
	{
	public:
		/**
		 * Describe a component, once and before the first scene uses it.
		 * @param name Appears in files, so it must stay the same
		 */
		template <typename Component>
		static ComponentBuilder<Component> Register(const std::string& name)
		{
			// EnTT stores nothing for a type without data, so there is nothing to point to or to copy
			constexpr bool isEmpty = std::is_empty_v<Component>;

			ComponentType type;
			type.Name = name;
			type.ID = entt::type_hash<Component>::value();
			type.Has = [](const entt::registry& registry, entt::entity entity) { return registry.all_of<Component>(entity); };
			type.Find = [](entt::registry& registry, entt::entity entity) -> void*
			{
				if constexpr (isEmpty)
					return nullptr;
				else
					return registry.try_get<Component>(entity);
			};
			type.Add = [](entt::registry& registry, entt::entity entity) { registry.emplace_or_replace<Component>(entity); };
			type.Remove = [](entt::registry& registry, entt::entity entity) { registry.remove<Component>(entity); };
			type.Copy = [](const entt::registry& from, entt::entity source, entt::registry& to, entt::entity target)
			{
				if constexpr (isEmpty)
				{
					to.emplace_or_replace<Component>(target);
				}
				else
				{
					// A copy first: the storage that the source is in can grow
					Component copy = from.get<Component>(source);
					to.emplace_or_replace<Component>(target, std::move(copy));
				}
			};
			return ComponentBuilder<Component>(AddType(std::move(type)));
		}

		/**
		 * For components that a system computes again anyway. Nobody shows, copies or saves them.
		 */
		template <typename Component>
		static void Ignore() { IgnoreType(entt::type_hash<Component>::value()); }

		static const std::deque<ComponentType>& GetAll();

		/**
		 * Connect the functions of OnRemoved() to a scene (Chapter 65). The engine does it for the active scene.
		 * A second call changes nothing.
		 */
		static void ConnectHooks(entt::registry& registry);

		/** nullptr if there is no type with this name. */
		static const ComponentType* Find(const std::string& name);

		/**
		 * Log each component of the entity that nobody has described. It would be missing in a copy or a file.
		 */
		static void WarnAboutUnknown(const entt::registry& registry, entt::entity entity);

	private:
		static ComponentType& AddType(ComponentType type);
		static void IgnoreType(entt::id_type id);
	};
}
