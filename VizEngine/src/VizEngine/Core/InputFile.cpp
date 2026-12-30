// VizEngine/src/VizEngine/Core/InputFile.cpp

#include "InputFile.h"
#include "JsonFiles.h"
#include "VizEngine/Log.h"

#include <spdlog/fmt/fmt.h>

#include <algorithm>

namespace VizEngine
{
	static BindingEntry ReadBinding(const json& entry, const std::string& action)
	{
		BindingEntry binding;
		const json group = entry.is_object() ? entry : json{ { "control", entry } };
		for (const auto& [part, value] : group.items())
		{
			if (part == "speed" && value.is_number()) binding.Speed = value.get<float>();
			else if (value.is_string()) binding.Controls.push_back({ part, value.get<std::string>() });
			else VP_CORE_WARN("Input: {} is no control, in the action \"{}\"", value.dump(), action);
		}
		return binding;
	}

	bool ReadInputFile(const std::string& text, std::vector<ActionEntry>& actions)
	{
		const bool isEmpty = std::all_of(text.begin(), text.end(), [](unsigned char c) { return c <= ' '; });
		const json root = isEmpty ? json::object() : json::parse(text, nullptr, false);  // false: no exception (Chapter 55)
		if (!root.is_object()) return false;

		actions.clear();
		for (const auto& [name, entry] : root.items())
		{
			if (!entry.is_object())
			{
				VP_CORE_WARN("Input: \"{}\" must be a group in braces, not {}", name, entry.dump());
				continue;
			}
			ActionEntry action;
			action.Name = name;
			if (const auto type = entry.find("type"); type != entry.end() && type->is_string()) action.Type = type->get<std::string>();
			if (const auto zone = entry.find("deadZone"); zone != entry.end() && zone->is_number()) action.DeadZone = zone->get<float>();
			if (const auto bindings = entry.find("bindings"); bindings != entry.end() && bindings->is_array())
				for (const json& binding : *bindings) action.Bindings.push_back(ReadBinding(binding, name));
			actions.push_back(std::move(action));
		}
		return true;
	}

	static std::string Quote(const std::string& text) { return json(text).dump(-1, ' ', false, json::error_handler_t::replace); }

	static std::string WriteBinding(const BindingEntry& binding)
	{
		if (binding.Controls.size() == 1 && binding.Controls.front().first == "control" && binding.Speed == 0.0f)
			return Quote(binding.Controls.front().second);

		std::string text;
		for (const auto& [part, control] : binding.Controls)
			text += (text.empty() ? "" : ", ") + Quote(part) + ": " + Quote(control);
		if (binding.Speed != 0.0f)
			text += fmt::format("{}\"speed\": {}", text.empty() ? "" : ", ", binding.Speed);
		return "{ " + text + " }";
	}

	std::string WriteInputFile(const std::vector<ActionEntry>& actions)
	{
		std::string text;
		for (const ActionEntry& action : actions)
		{
			std::string bindings;
			for (const BindingEntry& binding : action.Bindings)
				bindings += (bindings.empty() ? " " : ", ") + WriteBinding(binding);
			text += text.empty() ? "\n" : ",\n";
			text += fmt::format("  {}: {{ \"type\": {}, ", Quote(action.Name), Quote(action.Type));
			if (action.DeadZone) text += fmt::format("\"deadZone\": {}, ", *action.DeadZone);
			text += "\"bindings\": [" + bindings + (bindings.empty() ? "] }" : " ] }");
		}
		return "{" + text + "\n}\n";
	}
}
