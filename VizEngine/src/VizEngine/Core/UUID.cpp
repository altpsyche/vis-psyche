#include "UUID.h"

#include <cctype>
#include <random>

namespace VizEngine
{
	UUID UUID::Create()
	{
		// Asks the operating system. A generator like std::mt19937 is only as random as its seed
		static std::random_device device;
		std::uniform_int_distribution<uint64_t> random;
		UUID id{ random(device), random(device) };

		// The standard fixes 6 of the 128 bits. They say: version 4, made from random numbers
		id.High = (id.High & 0xFFFFFFFFFFFF0FFFull) | 0x0000000000004000ull;
		id.Low = (id.Low & 0x3FFFFFFFFFFFFFFFull) | 0x8000000000000000ull;
		return id;
	}

	// Every bit of the result depends on every bit of the number. These are the constants of splitmix64
	static uint64_t Mix(uint64_t x)
	{
		x += 0x9E3779B97F4A7C15ull;
		x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
		x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
		return x ^ (x >> 31);
	}

	UUID UUID::Combine(const UUID& copy, const UUID& part)
	{
		// Not copy ^ part: with the same copy twice, that would give the part again
		UUID id;
		id.High = Mix(Mix(Mix(Mix(copy.High) ^ copy.Low) ^ part.High) ^ part.Low);
		id.Low = Mix(id.High ^ copy.High ^ Mix(part.Low));

		// Version 8: the program decides how the number is made
		id.High = (id.High & 0xFFFFFFFFFFFF0FFFull) | 0x0000000000008000ull;
		id.Low = (id.Low & 0x3FFFFFFFFFFFFFFFull) | 0x8000000000000000ull;
		return id;
	}

	std::string UUID::ToText() const
	{
		std::string text;
		for (int i = 0; i < 32; i++)
		{
			if (i == 8 || i == 12 || i == 16 || i == 20) text += '-';
			const uint64_t half = i < 16 ? High : Low;
			text += "0123456789abcdef"[(half >> (60 - 4 * (i % 16))) & 15];
		}
		return text;
	}

	std::optional<UUID> UUID::FromText(const std::string& text)
	{
		if (text.size() != 36) return {};

		UUID id;
		for (size_t i = 0; i < text.size(); i++)
		{
			const auto c = static_cast<unsigned char>(text[i]);
			if (i == 8 || i == 13 || i == 18 || i == 23)
			{
				if (c != '-') return {};
				continue;
			}
			if (!std::isxdigit(c)) return {};

			// Every digit has 4 bits. The first 16 digits and their 2 hyphens are High
			uint64_t& half = i < 18 ? id.High : id.Low;
			half = half << 4 | static_cast<uint64_t>(std::isdigit(c) ? c - '0' : std::tolower(c) - 'a' + 10);
		}
		return id;
	}
}
