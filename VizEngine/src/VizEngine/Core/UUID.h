// VizEngine/src/VizEngine/Core/UUID.h
// Chapter 59: Scene Files — a random number that names one entity, in every scene and on every computer.

#pragma once

#include "VizEngine/Core.h"
#include <compare>
#include <cstdint>
#include <optional>
#include <string>

namespace VizEngine
{
	struct VizEngine_API UUID
	{
		uint64_t High = 0;
		uint64_t Low = 0;

		/** A new one. */
		static UUID Create();

		/** 32 hexadecimal digits in groups: f47ac10b-58cc-4372-a567-0e02b2c3d479 */
		std::string ToText() const;

		/** Nothing if the text is not a UUID. */
		static std::optional<UUID> FromText(const std::string& text);

		auto operator<=>(const UUID&) const = default;
	};
}
