// VizEngine/src/VizEngine/Core/ComponentRegistry.h
// Chapter 58: Component Registry — what each type of component is called and which fields it has.
// Chapter 58b: Environment — fields for a sky, a color and a choice from a list.
// Chapter 59: Scene Files — a field that points to another entity.
// Chapter 65: Scene Runtime — a function for removed components.
// Chapter 66: Behaviours — which functions a class has, and the field Enabled.
// Chapter 66b: Messages — which messages a class receives, and a field that chooses one.
// Chapter 66d: The Game as a Library — forgets the types of a game.
// Chapter 67c: Preferences — help for a field. FieldFile uses the descriptions for objects that are no components.
// Chapter 69d: Missing Prefabs — a field knows whether it is a material.
// Chapter 70c: Values of Materials — fields for a color with alpha, a texture and the alpha mode.
// Chapter 70d: Lists and Prefab References — a field can be a list, a prefab or a scene.
// Chapter 71b: Viewport Helpers — a component can have a shape and an icon.

#pragma once

#include "VizEngine/Core.h"
#include "VizEngine/Core/Behaviour.h"
#include "VizEngine/Core/Material.h"
#include "VizEngine/Core/Messages.h"
#include "glm.hpp"
#include <entt/core/type_info.hpp>
#include <entt/entity/registry.hpp>
#include <deque>
#include <functional>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace VizEngine
{
	class Mesh;
	class Sky;
	struct ShapeInput;

	// For each type, a pointer to one value and a pointer to a list of them (Chapter 70d).
	// Not for bool: std::vector<bool> stores bits, and there is no pointer to a bit
	template <typename... Types>
	using WithLists = std::variant<bool*, Material::AlphaMode*, Types*..., std::vector<Types>*...>;

	// Points to one field of one component. These are the types that a field can have
	using FieldValue = WithLists<float, int, std::string, glm::vec3, glm::vec4,  // A vec4 is a color with alpha (Chapter 70c)
		std::shared_ptr<Mesh>, std::shared_ptr<Material>, std::shared_ptr<Sky>, std::shared_ptr<Texture>,
		entt::entity, MessageName, std::shared_ptr<const Prefab>, SceneLink>;

	// The type of one value of a field (Chapter 70d)
	template <typename Value> struct ElementOf { using Type = Value; };
	template <typename Value> struct ElementOf<std::vector<Value>> { using Type = Value; };

	// A new element of a list (Chapter 70d). An entity with the number 0 would be a real one
	template <typename Type>
	Type MakeElement()
	{
		if constexpr (std::is_same_v<Type, entt::entity>)
			return entt::null;
		else
			return Type();
	}

	/**
	 * Visits all values of one type in a field: the value itself, each element of a list, or nothing if the type is another one (Chapter 70d).
	 * @param function Gets the value and its number in the list, or -1
	 */
	template <typename Type, typename Function>
	void ForEachValue(const FieldValue& field, const Function& function)
	{
		if (auto* const* value = std::get_if<Type*>(&field))
			function(**value, -1);
		else if (auto* const* list = std::get_if<std::vector<Type>*>(&field))
		{
			for (size_t i = 0; i < (*list)->size(); i++)
				function((**list)[i], static_cast<int>(i));
		}
	}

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
		std::string Help = {};  // Appears under the mouse (Chapter 67c)
		bool IsMaterial = false;  // In a file, it can be the number of a material (Chapter 69d)
		TextureUse Use = TextureUse::Data;  // Of a texture (Chapter 70c)
		bool IsList = false;  // The rest describes each element (Chapter 70d)
	};

	// A function of a behaviour that gets a message (Chapter 66b)
	struct MessageReceiver
	{
		entt::id_type Message = 0;  // The number that EnTT gives to the type of the message
		void (*Call)(Behaviour& behaviour, const void* message, entt::entity sender) = nullptr;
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

		// How an editor shows it in the viewport (Chapter 71b)
		void (*DrawShape)(const entt::registry& registry, entt::entity entity, const ShapeInput& input) = nullptr;
		std::string Icon;  // A letter of "Font Awesome 6 Free"

		// Only for a class that inherits from Behaviour (Chapter 66)
		Behaviour* (*FindBehaviour)(entt::registry& registry, entt::entity entity) = nullptr;  // nullptr if there is none, or if the entity is gone
		bool HasFixedUpdate = false;  // The engine does not visit a class for a function that it does not have
		bool HasUpdate = false;
		bool HasLateUpdate = false;
		std::string Stage;            // Its name in the CPUTimer
		std::vector<MessageReceiver> Receivers;  // Chapter 66b
	};

	/**
	 * What Register() returns. Each function adds to the description and returns the builder again.
	 */
	template <typename Component>
	class ComponentBuilder
	{
	public:
		explicit ComponentBuilder(ComponentType& type) : m_Type(type) {}

		// The member can belong to a class that Component inherits from (Chapter 66)
		template <typename Value, typename Owner>
		ComponentBuilder& Field(const std::string& name, Value Owner::* member, const FieldRange& range = {})
		{
			using Element = typename ElementOf<Value>::Type;
			static_assert(std::is_constructible_v<FieldValue, Value*>, "A field cannot have this type. There are no lists of bool");
			// The compiler knows the type here. Later there is only a void*
			auto get = [member](void* component) { return FieldValue(&(static_cast<Component*>(component)->*member)); };
			m_Type.Fields.push_back({ name, get, range });
			m_Type.Fields.back().IsMaterial = std::is_same_v<Element, std::shared_ptr<Material>>;
			m_Type.Fields.back().IsList = !std::is_same_v<Element, Value>;
			return *this;
		}

		// An angle in radians. People see and write degrees
		template <typename Value, typename Owner>
		ComponentBuilder& Degrees(const std::string& name, Value Owner::* member)
		{
			static_assert(std::is_same_v<typename ElementOf<Value>::Type, glm::vec3>, "Angles are a vec3");
			Field(name, member, { 0.0f, 0.0f, 1.0f });
			m_Type.Fields.back().Degrees = true;
			return *this;
		}

		// A color from 0 to 1. The picker cannot set brighter ones (Chapter 58b)
		template <typename Value, typename Owner>
		ComponentBuilder& Color(const std::string& name, Value Owner::* member)
		{
			static_assert(std::is_same_v<typename ElementOf<Value>::Type, glm::vec3>, "A color is a vec3. A vec4 is always one, with alpha");
			Field(name, member);
			m_Type.Fields.back().Color = true;
			return *this;
		}

		// The same image can be a color or data. Loading has to know which (Chapter 56b)
		template <typename Value, typename Owner>
		ComponentBuilder& Texture(const std::string& name, Value Owner::* member, TextureUse use)
		{
			static_assert(std::is_same_v<typename ElementOf<Value>::Type, std::shared_ptr<VizEngine::Texture>>, "This field is no texture");
			Field(name, member);
			m_Type.Fields.back().Use = use;
			return *this;
		}

		// A number that stands for one of these names. Files contain the name (Chapter 58b)
		template <typename Value, typename Owner>
		ComponentBuilder& Choice(const std::string& name, Value Owner::* member, const std::vector<std::string>& choices)
		{
			static_assert(std::is_same_v<typename ElementOf<Value>::Type, int> || std::is_same_v<Value, Material::AlphaMode>, "Only a number or the mode of a material can have names");
			Field(name, member);
			m_Type.Fields.back().Choices = choices;
			return *this;
		}

		// For the field before it: what it does, in a sentence (Chapter 67c)
		ComponentBuilder& Help(const std::string& text)
		{
			m_Type.Fields.back().Help = text;
			return *this;
		}

		// State that only a system changes. A copy without it would be wrong
		template <typename Value, typename Owner>
		ComponentBuilder& Hidden(const std::string& name, Value Owner::* member)
		{
			Field(name, member);
			m_Type.Fields.back().Hidden = true;
			return *this;
		}

		// A function that EnTT calls before a component of this type goes, also with its whole entity (Chapter 65)
		template <void (*Function)(entt::registry&, entt::entity)>
		ComponentBuilder& OnRemoved()
		{
			static_assert(!std::is_base_of_v<Behaviour, Component>, "A behaviour has OnDestroy() for this");
			m_Type.ConnectHook = [](entt::registry& registry)
			{
				registry.on_destroy<Component>().template connect<Function>();
			};
			return *this;
		}

		// A function that adds lines for this component to the viewport of an editor (Chapter 71b):
		// void DrawShape(const ShapeInput& input) const, or void DrawLane(const Lane& lane, const ShapeInput& input).
		// No game runs then, so a behaviour has not started, and only its fields have values
		template <auto Function>
		ComponentBuilder& Shape()
		{
			static_assert(!std::is_empty_v<Component>, "A type without data has nothing to draw");
			m_Type.DrawShape = [](const entt::registry& registry, entt::entity entity, const ShapeInput& input)
			{
				std::invoke(Function, registry.get<Component>(entity), input);
			};
			return *this;
		}

		// A letter of "Font Awesome 6 Free" in UTF-8, for the viewport and the tree of an editor (Chapter 71b)
		ComponentBuilder& Icon(const std::string& letter)
		{
			m_Type.Icon = letter;
			return *this;
		}

		// A public function of a behaviour: void OnActivate(const Activate& message, entt::entity sender) (Chapter 66b)
		template <auto Function>
		ComponentBuilder& Receives()
		{
			static_assert(std::is_base_of_v<Behaviour, Component>, "Only a behaviour can receive messages");
			AddReceiver<Function>(Function);
			return *this;
		}

		ComponentBuilder& NotInInspector() { m_Type.InInspector = false; return *this; }
		ComponentBuilder& NotRemovable() { m_Type.Removable = false; return *this; }
		ComponentBuilder& NotSaved() { m_Type.Saved = false; return *this; }

	private:
		// The compiler takes the type of the message from the function
		template <auto Function, typename Owner, typename Message>
		void AddReceiver(void (Owner::*)(const Message&, entt::entity))
		{
			m_Type.Receivers.push_back({ entt::type_hash<Message>::value(), [](Behaviour& behaviour, const void* message, entt::entity sender)
			{
				(static_cast<Component&>(behaviour).*Function)(*static_cast<const Message*>(message), sender);
			} });
		}

		ComponentType& m_Type;
	};

	// Compares &Class::OnUpdate with the function of Behaviour. They are the same if the class has none of its own.
	// A private function has no address here, so it counts as its own (Chapter 66)
#define VP_HAS_OWN(Class, Function) \
	(!requires { requires std::is_same_v<decltype(&Class::Function), decltype(&Behaviour::Function)>; })

	// OnUpdate() without a float would only hide the function of Behaviour, and nobody would call it
#define VP_CHECK_SIGNATURE(Class, Function, Parameter) \
	static_assert(!requires { &Class::Function; } \
		|| requires { requires std::is_convertible_v<decltype(&Class::Function), void (Class::*)(Parameter)>; }, \
		"This function of a behaviour has to be: void " #Function "(" #Parameter ")")

	// What Register() finds out about a behaviour (Chapter 66)
	template <typename Class>
	void DescribeBehaviour(ComponentType& type)
	{
		VP_CHECK_SIGNATURE(Class, OnStart, );
		VP_CHECK_SIGNATURE(Class, OnEnable, );
		VP_CHECK_SIGNATURE(Class, OnFixedUpdate, float);
		VP_CHECK_SIGNATURE(Class, OnUpdate, float);
		VP_CHECK_SIGNATURE(Class, OnLateUpdate, float);
		VP_CHECK_SIGNATURE(Class, OnDisable, );
		VP_CHECK_SIGNATURE(Class, OnDestroy, );
		type.HasFixedUpdate = VP_HAS_OWN(Class, OnFixedUpdate);
		type.HasUpdate = VP_HAS_OWN(Class, OnUpdate);
		type.HasLateUpdate = VP_HAS_OWN(Class, OnLateUpdate);
		type.Stage = "Behaviour: " + type.Name;

		type.FindBehaviour = [](entt::registry& registry, entt::entity entity) -> Behaviour*
		{
			return registry.valid(entity) ? registry.try_get<Class>(entity) : nullptr;
		};

		type.Remove = Scene::RemoveNow<Class>;

		// For somebody who goes straight to the registry. Other components of the entity can be gone then
		type.ConnectHook = [](entt::registry& registry)
		{
			registry.on_destroy<Class>().template connect<&Scene::EndNow<Class>>();
		};
	}
#undef VP_HAS_OWN
#undef VP_CHECK_SIGNATURE

	// Add a component, or put a new one in the place of the old one. A behaviour ends before (Chapter 66)
	template <typename Component, typename... Values>
	void Replace(entt::registry& registry, entt::entity entity, Values&&... values)
	{
		if constexpr (std::is_base_of_v<Behaviour, Component>)
		{
			Scene::RemoveNow<Component>(registry, entity);
			registry.emplace<Component>(entity, std::forward<Values>(values)...);
		}
		else
			registry.emplace_or_replace<Component>(entity, std::forward<Values>(values)...);
	}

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
			type.Add = [](entt::registry& registry, entt::entity entity) { Replace<Component>(registry, entity); };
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
					Replace<Component>(to, target, std::move(copy));
				}
			};
			if constexpr (std::is_base_of_v<Behaviour, Component>)
			{
				// Chapter 66
				static_assert(std::is_convertible_v<Component*, Behaviour*>, "A behaviour has to inherit in public: class Door : public Behaviour");
				DescribeBehaviour<Component>(type);
				return ComponentBuilder<Component>(AddType(std::move(type))).Field("Enabled", &Behaviour::Enabled);
			}
			else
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

		/** Forget all types but the first ones, before the library that the others come from goes (Chapter 66d). */
		static void KeepFirst(size_t count);

	private:
		static ComponentType& AddType(ComponentType type);
		static void IgnoreType(entt::id_type id);
	};
}
