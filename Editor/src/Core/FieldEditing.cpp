// Editor/src/Core/FieldEditing.cpp

#include "FieldEditing.h"

#include <VizEngine/Core/Assets.h>
#include <VizEngine/Core/Components.h>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <numeric>
#include <type_traits>

namespace Editor
{
	using VizEngine::FieldValue;

	// Chapter 70d
	template <typename Type> constexpr bool IsList = false;
	template <typename Element> constexpr bool IsList<std::vector<Element>> = true;

	static int Count(const FieldValue& value)
	{
		return std::visit([](const auto* pointer)
		{
			if constexpr (IsList<std::remove_cvref_t<decltype(*pointer)>>)
				return static_cast<int>(pointer->size());
			else
				return 0;
		}, value);
	}

	FieldValue FieldPlace::Get(entt::registry& registry, entt::entity entity) const
	{
		void* object = Link ? std::get<std::shared_ptr<VizEngine::Material>*>(Link->Get(Owner->Find(registry, entity)))->get() : Type->Find(registry, entity);
		const FieldValue value = Field->Get(object);
		if (Element < 0) return value;
		return std::visit([&](auto* pointer) -> FieldValue
		{
			if constexpr (IsList<std::remove_cvref_t<decltype(*pointer)>>)
				return &(*pointer)[Element];
			else
				return pointer;
		}, value);
	}

	bool FieldPlace::Exists(entt::registry& registry, entt::entity entity) const
	{
		if (!registry.valid(entity) || !(Link ? Owner : Type)->Has(registry, entity)) return false;
		return Element < 0 || Element < CountElements(registry, entity, *this);
	}

	StoredValue ReadValue(const FieldValue& value)
	{
		return std::visit([](const auto* pointer) -> StoredValue { return *pointer; }, value);
	}

	static void WriteValue(const FieldValue& to, const StoredValue& value)
	{
		std::visit([&](auto* pointer)
		{
			// A value of another type changes nothing
			if (const auto* same = std::get_if<std::remove_pointer_t<decltype(pointer)>>(&value)) *pointer = *same;
		}, to);
	}

	// After a change of its file, a prefab is a new object with the same path (Chapter 60)
	template <typename Type>
	static bool IsEqual(const Type& a, const Type& b)
	{
		if constexpr (std::is_same_v<Type, std::shared_ptr<const VizEngine::Prefab>>)
			return VizEngine::Assets::FindID(a) == VizEngine::Assets::FindID(b);
		else if constexpr (IsList<Type>)
			return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](const auto& one, const auto& other) { return IsEqual(one, other); });
		else
			return a == b;
	}

	static bool IsSame(const FieldValue& a, const StoredValue& b)
	{
		return std::visit([&](const auto* pointer)
		{
			const auto* other = std::get_if<std::remove_cvref_t<decltype(*pointer)>>(&b);
			return other && IsEqual(*pointer, *other);
		}, a);
	}

	bool HasValue(entt::registry& registry, const Entities& entities, const FieldPlace& place, const StoredValue& value)
	{
		return std::all_of(entities.begin(), entities.end(), [&](entt::entity entity) { return IsSame(place.Get(registry, entity), value); });
	}

	bool HasSameValue(entt::registry& registry, const Entities& entities, const FieldPlace& place)
	{
		return HasValue(registry, entities, place, ReadValue(place.Get(registry, entities.front())));
	}

	void SetValue(entt::registry& registry, const Entities& entities, const FieldPlace& place, const StoredValue& value)
	{
		for (entt::entity entity : entities)
		{
			WriteValue(place.Get(registry, entity), value);
			if (place.Link) continue;
			// It does not wait for a missing part any more (Chapter 69d)
			auto* kept = registry.try_get<VizEngine::KeptReferences>(entity);
			if (!kept) continue;
			if (place.Element < 0)
				kept->Forget(place.Type->Name, place.Field->Name);
			else
				kept->IDs.erase(VizEngine::KeptReferences::GetKey(place.Type->Name, place.Field->Name, place.Element));
		}
	}

	// =========================================================================
	// Lists (Chapter 70d)
	// =========================================================================

	int CountElements(entt::registry& registry, entt::entity entity, const FieldPlace& place)
	{
		FieldPlace whole = place;
		whole.Element = -1;
		return Count(whole.Get(registry, entity));
	}

	bool HasSameCount(entt::registry& registry, const Entities& entities, const FieldPlace& place)
	{
		const int count = CountElements(registry, entities.front(), place);
		return std::all_of(entities.begin(), entities.end(), [&](entt::entity entity) { return CountElements(registry, entity, place) == count; });
	}

	void Arrange(entt::registry& registry, const Entities& entities, const FieldPlace& place, const std::vector<int>& order)
	{
		using VizEngine::KeptReferences;
		for (entt::entity entity : entities)
		{
			std::vector<int> known;  // Without the numbers that this list does not have
			const int count = CountElements(registry, entity, place);
			std::copy_if(order.begin(), order.end(), std::back_inserter(known), [&](int element) { return element < count; });

			std::visit([&](auto* pointer)
			{
				using List = std::remove_cvref_t<decltype(*pointer)>;
				if constexpr (IsList<List>)
				{
					List list;
					for (int element : known)
						list.push_back(element < 0 ? VizEngine::MakeElement<typename List::value_type>() : (*pointer)[element]);
					*pointer = std::move(list);
				}
			}, place.Get(registry, entity));

			// What waits for a missing part moves too (Chapter 69d)
			auto* kept = registry.try_get<KeptReferences>(entity);
			if (!kept) continue;
			const auto old = kept->IDs;
			kept->Forget(place.Type->Name, place.Field->Name);
			for (size_t i = 0; i < known.size(); i++)
			{
				const auto id = known[i] < 0 ? old.end() : old.find(KeptReferences::GetKey(place.Type->Name, place.Field->Name, known[i]));
				if (id != old.end()) kept->IDs[KeptReferences::GetKey(place.Type->Name, place.Field->Name, static_cast<int>(i))] = id->second;
			}
		}
	}

	std::vector<int> MakeOrder(int count)
	{
		std::vector<int> order(count);
		std::iota(order.begin(), order.end(), 0);
		return order;
	}

	std::vector<int> MoveInOrder(std::vector<int> order, int element, int before)
	{
		order.insert(order.begin() + before, order[element]);
		order.erase(order.begin() + (element < before ? element : element + 1));
		return order;
	}

	// =========================================================================
	// Defaults
	// =========================================================================

	std::optional<StoredValue> GetDefault(const FieldPlace& place)
	{
		if (place.Element >= 0) return std::nullopt;
		// A registry of its own, so that no behaviour starts and nobody sees the component
		entt::registry registry;
		VizEngine::Material material;  // Chapter 70c
		const entt::entity entity = registry.create();
		if (!place.Link) place.Type->Add(registry, entity);
		const FieldValue value = place.Field->Get(place.Link ? &material : place.Type->Find(registry, entity));
		return std::visit([&](const auto* pointer) -> std::optional<StoredValue>
		{
			using Type = typename VizEngine::ElementOf<std::remove_cvref_t<decltype(*pointer)>>::Type;
			if constexpr (std::is_arithmetic_v<Type> || std::is_same_v<Type, std::string> || std::is_same_v<Type, glm::vec3> || std::is_same_v<Type, glm::vec4>
				|| std::is_same_v<Type, VizEngine::MessageName> || std::is_same_v<Type, VizEngine::SceneLink> || std::is_same_v<Type, VizEngine::Material::AlphaMode>)
				return *pointer;
			else
				return std::nullopt;
		}, value);
	}

	// =========================================================================
	// Numbers
	// =========================================================================

	int CountNumbers(const FieldPlace& place, const FieldValue& value)
	{
		if (place.Field->Color || !place.Field->Choices.empty()) return 0;
		if (std::holds_alternative<glm::vec3*>(value)) return 3;
		return std::holds_alternative<float*>(value) || std::holds_alternative<int*>(value) ? 1 : 0;
	}

	double GetNumber(const FieldPlace& place, const FieldValue& value, int index)
	{
		if (auto* const* number = std::get_if<float*>(&value)) return **number;
		if (auto* const* number = std::get_if<int*>(&value)) return **number;
		const float number = (*std::get<glm::vec3*>(value))[index];
		return place.Field->Degrees ? glm::degrees(number) : number;
	}

	void SetNumber(const FieldPlace& place, const FieldValue& value, int index, double number)
	{
		if (auto* const* target = std::get_if<float*>(&value))
			**target = static_cast<float>(number);
		else if (auto* const* whole = std::get_if<int*>(&value))
			**whole = static_cast<int>(std::lround(std::clamp(number, -2147483648.0, 2147483647.0)));
		else
			(*std::get<glm::vec3*>(value))[index] = static_cast<float>(place.Field->Degrees ? glm::radians(number) : number);
	}

	bool HasSameNumber(entt::registry& registry, const Entities& entities, const FieldPlace& place, int index)
	{
		const double first = GetNumber(place, place.Get(registry, entities.front()), index);
		return std::all_of(entities.begin(), entities.end(),
			[&](entt::entity entity) { return GetNumber(place, place.Get(registry, entity), index) == first; });
	}

	// =========================================================================
	// From the start of a change to its end
	// =========================================================================

	// A pointer to the stored value, so that the functions above work with it too
	static FieldValue PointTo(StoredValue& value)
	{
		return std::visit([](auto& stored) -> FieldValue { return &stored; }, value);
	}

	void NumberChange::Begin(entt::registry& registry, const Entities& entities, const FieldPlace& place, int index)
	{
		m_Entities = entities;
		m_Place = place;
		m_Index = index;
		m_Before.clear();
		for (entt::entity entity : entities)
			m_Before.push_back(ReadValue(place.Get(registry, entity)));
	}

	bool NumberChange::Exists(entt::registry& registry, size_t entity) const
	{
		return m_Place.Exists(registry, m_Entities[entity]);
	}

	void NumberChange::Set(entt::registry& registry, size_t entity, double number, bool keepProportions)
	{
		if (!Exists(registry, entity)) return;
		const FieldValue value = m_Place.Get(registry, m_Entities[entity]);
		const FieldValue before = PointTo(m_Before[entity]);
		const double old = GetNumber(m_Place, before, m_Index);
		WriteValue(value, m_Before[entity]);  // The other numbers start from there too
		if (number == old) return;            // Degrees and back is not always the same number (Chapter 58)

		if (keepProportions && old != 0.0)
		{
			for (int i = 0; i < CountNumbers(m_Place, value); i++)
			{
				if (i != m_Index) SetNumber(m_Place, value, i, GetNumber(m_Place, before, i) * number / old);
			}
		}
		SetNumber(m_Place, value, m_Index, number);
	}

	void NumberChange::Drag(entt::registry& registry, double number, bool isShift, bool keepProportions)
	{
		if (!IsActive()) return;
		const VizEngine::FieldRange& range = m_Place.Field->Range;
		const double difference = number - GetNumber(m_Place, PointTo(m_Before.front()), m_Index);
		for (size_t i = 0; i < m_Entities.size(); i++)
		{
			double wanted = number;
			if (isShift && i > 0)
			{
				const double old = GetNumber(m_Place, PointTo(m_Before[i]), m_Index);
				wanted = old + difference;
				// Code and files can set values outside of the range. Those stay possible
				if (range.Min < range.Max)
					wanted = std::clamp(wanted, std::min<double>(range.Min, old), std::max<double>(range.Max, old));
			}
			Set(registry, i, wanted, keepProportions);
		}
	}

	void NumberChange::Type(entt::registry& registry, const Calculation& calculation, bool keepProportions)
	{
		for (size_t i = 0; i < m_Entities.size(); i++)
			Set(registry, i, calculation.Apply(GetNumber(m_Place, PointTo(m_Before[i]), m_Index)), keepProportions);
	}

	void NumberChange::Cancel(entt::registry& registry)
	{
		for (size_t i = 0; i < m_Entities.size(); i++)
		{
			if (Exists(registry, i)) WriteValue(m_Place.Get(registry, m_Entities[i]), m_Before[i]);
		}
		End();
	}
}
