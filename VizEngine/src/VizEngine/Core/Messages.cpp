#include "Messages.h"
#include "ComponentRegistry.h"
#include "VizEngine/Log.h"

#include <algorithm>
#include <set>

namespace VizEngine
{
	static std::vector<MessageType> s_Types;
	static int s_Depth = 0;             // How many Send() are running inside of each other
	static bool s_IsDropping = false;   // There was a circle, and the first Send() has not returned yet

	// Counts also when a receiver throws
	struct Level
	{
		Level() { s_Depth++; }
		~Level() { s_Depth--; }
	};

	int Messages::Deliver(Scene& scene, entt::entity receiver, const entt::type_info& type, const void* message, entt::entity sender)
	{
		if (!scene.TakesMessages()) return 0;

		if (s_Depth == 0) s_IsDropping = false;
		if (s_Depth == MaxDepth && !s_IsDropping)
		{
			// A limit alone would not help: with two messages per function, the calls double with each level
			VP_CORE_ERROR("{} messages inside of each other, the last one is {}. Do two behaviours answer each other? "
				"Nobody gets a message until the first one is done", MaxDepth, type.name());
			s_IsDropping = true;
		}
		if (s_IsDropping) return 0;

		const Level level;
		const Scene::HoldRemovals hold(scene);
		int count = 0;
		for (const ComponentType& component : ComponentRegistry::GetAll())
		{
			for (const MessageReceiver& function : component.Receivers)
			{
				if (function.Message != type.hash()) continue;
				Behaviour* behaviour = component.FindBehaviour(scene.GetRegistry(), receiver);
				if (!behaviour) continue;

				// Not only the state, which changes at two points of a frame. Each function can switch the next receiver off
				const auto isActive = [&] { return behaviour->Enabled && scene.IsActive(receiver); };
				const auto isOneOf = [&](BehaviourState a, BehaviourState b) { return behaviour->GetState() == a || behaviour->GetState() == b; };
				if (isActive() && isOneOf(BehaviourState::New, BehaviourState::Off) && scene.CanStart())
					behaviour->SwitchOn(scene, receiver);
				if (!isActive() || !isOneOf(BehaviourState::Starting, BehaviourState::On)) continue;

				function.Call(*behaviour, message, sender);
				count++;
			}
		}
		return count;
	}

	int Messages::Send(Scene& scene, entt::entity receiver, const MessageName& name, entt::entity sender)
	{
		const MessageType* type = name.Value.empty() ? nullptr : Find(name.Value);
		return type ? type->Send(scene, receiver, sender) : 0;
	}

	const std::vector<MessageType>& Messages::GetAll() { return s_Types; }

	const MessageType* Messages::Find(const std::string& name)
	{
		const auto type = std::find_if(s_Types.begin(), s_Types.end(), [&](const MessageType& each) { return each.Name == name; });
		if (type != s_Types.end()) return &*type;

		static std::set<std::string> s_Warned;
		if (s_Warned.insert(name).second)
			VP_CORE_WARN("Nobody has registered the message \"{}\". It has no effect, but it is kept", name);
		return nullptr;
	}

	void Messages::KeepFirst(size_t count) { s_Types.resize(count); }

	void Messages::AddType(const MessageType& type)
	{
		if (std::any_of(s_Types.begin(), s_Types.end(), [&](const MessageType& each) { return each.Name == type.Name; }))
		{
			VP_CORE_ERROR("There is already a message with the name \"{}\"", type.Name);
			return;
		}
		s_Types.push_back(type);
	}
}
