// VizEngine/src/VizEngine/Core/Messages.h
// Chapter 66b: Messages — tells an entity that something has happened. Its behaviours decide what that means.
// Chapter 66d: The Game as a Library — forgets the messages of a game.

#pragma once

#include "VizEngine/Core.h"
#include <entt/core/type_info.hpp>
#include <entt/entity/entity.hpp>
#include <string>
#include <type_traits>
#include <vector>

namespace VizEngine
{
	class Scene;

	// A message that the inspector chooses, as a field of a behaviour. Empty: none
	struct MessageName
	{
		std::string Value;
		bool operator==(const MessageName&) const = default;  // Chapter 70d
	};

	// A message that has a name
	struct MessageType
	{
		std::string Name;
		int (*Send)(Scene& scene, entt::entity receiver, entt::entity sender) = nullptr;
	};

	/**
	 * A message is a struct. A behaviour says with Receives() which ones it wants, see ComponentBuilder.
	 */
	class VizEngine_API Messages
	{
	public:
		// More messages inside of each other are a circle
		static constexpr int MaxDepth = 32;

		/**
		 * Call the functions of all behaviours of this entity that receive the message, before Send() returns.
		 * Children get nothing. A receiver that has not started yet, or is still off although nothing
		 * switches it off any more, comes on first.
		 *
		 * Works everywhere, also in a system. What the receivers want to remove goes at the end of the next phase.
		 * Nobody gets a message while the game is stopped or the scene is being cleared, and nobody starts
		 * because of a message from OnDisable() or OnDestroy() of a behaviour that ends.
		 * @param sender The entity that sends it, entt::null for the engine
		 * @return How many have received it
		 */
		template <typename Message>
		static int Send(Scene& scene, entt::entity receiver, const Message& message, entt::entity sender = entt::null)
		{
			return Deliver(scene, receiver, entt::type_id<Message>(), &message, sender);
		}

		/** The same for a message that somebody has chosen in the inspector. 0 without one, or if nobody knows it. */
		static int Send(Scene& scene, entt::entity receiver, const MessageName& name, entt::entity sender = entt::null);

		/**
		 * Give a message a name, so that the inspector and files can use it. Before the first scene.
		 * @param name Appears in files, so it must stay the same
		 */
		template <typename Message>
		static void Register(const std::string& name)
		{
			static_assert(std::is_empty_v<Message>, "Only a message without data can have a name. Nobody could fill in the data");
			AddType({ name, [](Scene& scene, entt::entity receiver, entt::entity sender)
				{ return Send(scene, receiver, Message{}, sender); } });
		}

		/** All messages that have a name. */
		static const std::vector<MessageType>& GetAll();

		/** nullptr if nobody has registered this name. The log says so once. */
		static const MessageType* Find(const std::string& name);

		/** Forget all names but the first ones, before the library that the others come from goes (Chapter 66d). */
		static void KeepFirst(size_t count);

	private:
		static int Deliver(Scene& scene, entt::entity receiver, const entt::type_info& type, const void* message, entt::entity sender);
		static void AddType(const MessageType& type);
	};
}
