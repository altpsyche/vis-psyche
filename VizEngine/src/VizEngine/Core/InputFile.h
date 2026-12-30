// VizEngine/src/VizEngine/Core/InputFile.h
// Chapter 73b: Editing Actions — what assets/input.json says, word for word, so that an editor can write it again.

#pragma once

#include "VizEngine/Core.h"

#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace VizEngine
{
	/** One entry in the list "bindings". A name can be wrong, because the file is only read here, and not understood. */
	struct BindingEntry
	{
		// The part and its control, such as { "up", "W" }. A control alone has the part "control"
		std::vector<std::pair<std::string, std::string>> Controls;
		float Speed = 0.0f;  // 0: none

		bool operator==(const BindingEntry&) const = default;
	};

	struct ActionEntry
	{
		std::string Name;
		std::string Type;
		std::optional<float> DeadZone;
		std::vector<BindingEntry> Bindings;

		bool operator==(const ActionEntry&) const = default;
	};

	/** @return False if it is no JSON object. Then the list stays as it is. Empty text is a file without actions */
	VizEngine_API bool ReadInputFile(const std::string& text, std::vector<ActionEntry>& actions);

	/** One line for each action. So version control shows which one has changed. */
	VizEngine_API std::string WriteInputFile(const std::vector<ActionEntry>& actions);
}
