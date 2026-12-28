// Editor/src/Core/Calculation.h
// Chapter 70: Inspector — what somebody types into a number field.

#pragma once

#include <optional>
#include <string>

namespace Editor
{
	/** "3*0.25" is a new value. "+= 2" changes the old one, which can be another one in each selected entity. */
	struct Calculation
	{
		char Operator = '\0';  // One of + - * /, or none for a new value
		double Number = 0.0;

		double Apply(double old) const;
	};

	/** Numbers, + - * / and brackets. Nothing if the text makes no sense, or if the result is no number. */
	std::optional<Calculation> ReadCalculation(const std::string& text);
}
