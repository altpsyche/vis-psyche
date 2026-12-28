// Editor/src/Core/Calculation.cpp

#include "Calculation.h"

#include <charconv>
#include <cmath>

namespace Editor
{
	double Calculation::Apply(double old) const
	{
		switch (Operator)
		{
			case '+': return old + Number;
			case '-': return old - Number;
			case '*': return old * Number;
			case '/': return old / Number;
			default: return Number;
		}
	}

	// One function for each rank: a sum consists of products, a product of single values, and a value can be a sum in brackets
	class Reader
	{
	public:
		explicit Reader(const std::string& text) : m_Place(text.data()), m_End(text.data() + text.size()) {}

		std::optional<double> ReadAll()
		{
			const double result = ReadSum();
			SkipSpaces();
			if (m_HasFailed || m_Place != m_End || !std::isfinite(result)) return std::nullopt;
			return result;
		}

	private:
		double ReadSum()
		{
			double sum = ReadProduct();
			while (true)
			{
				if (Take('+')) sum += ReadProduct();
				else if (Take('-')) sum -= ReadProduct();
				else return sum;
			}
		}

		double ReadProduct()
		{
			double product = ReadValue();
			while (true)
			{
				if (Take('*')) product *= ReadValue();
				else if (Take('/')) product /= ReadValue();
				else return product;
			}
		}

		double ReadValue()
		{
			if (Take('-')) return -ReadValue();
			if (Take('+')) return ReadValue();
			if (Take('('))
			{
				const double sum = ReadSum();
				m_HasFailed |= !Take(')');
				return sum;
			}
			SkipSpaces();
			double number = 0.0;
			const auto [end, error] = std::from_chars(m_Place, m_End, number);
			m_HasFailed |= error != std::errc();
			m_Place = end;
			return number;
		}

		void SkipSpaces()
		{
			while (m_Place != m_End && *m_Place == ' ') m_Place++;
		}

		bool Take(char wanted)
		{
			SkipSpaces();
			if (m_Place == m_End || *m_Place != wanted) return false;
			m_Place++;
			return true;
		}

		const char* m_Place;
		const char* m_End;
		bool m_HasFailed = false;
	};

	std::optional<Calculation> ReadCalculation(const std::string& text)
	{
		Calculation result;
		std::string rest = text;
		const size_t first = text.find_first_not_of(' ');
		if (first != std::string::npos && first + 1 < text.size() && text[first + 1] == '=' && std::string("+-*/").find(text[first]) != std::string::npos)
		{
			result.Operator = text[first];
			rest = text.substr(first + 2);
		}
		const auto number = Reader(rest).ReadAll();
		if (!number || (result.Operator == '/' && *number == 0.0)) return std::nullopt;
		result.Number = *number;
		return result;
	}
}
