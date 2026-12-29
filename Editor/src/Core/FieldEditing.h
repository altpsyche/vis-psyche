// Editor/src/Core/FieldEditing.h
// Chapter 70: Inspector — one value of several entities.
// Chapter 70c: Values of Materials — a value that belongs to the material of an entity.

#pragma once

#include "Calculation.h"

#include <VizEngine/Core/ComponentRegistry.h>

#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace Editor
{
	using Entities = std::vector<entt::entity>;  // In this file, the first one is the main one

	/** FieldValue points to a value in a component. This is the value itself, with the same list of types. */
	template <typename Pointers> struct ValuesOf;
	template <typename... Types> struct ValuesOf<std::variant<Types*...>> { using Type = std::variant<Types...>; };
	using StoredValue = ValuesOf<VizEngine::FieldValue>::Type;

	StoredValue ReadValue(const VizEngine::FieldValue& value);

	/** A field that all these entities have. */
	struct FieldPlace
	{
		const VizEngine::ComponentType* Type = nullptr;
		const VizEngine::ComponentField* Field = nullptr;

		// For a value of a material: the field of the component that points to the material (Chapter 70c)
		const VizEngine::ComponentType* Owner = nullptr;
		const VizEngine::ComponentField* Link = nullptr;

		VizEngine::FieldValue Get(entt::registry& registry, entt::entity entity) const;
		bool Exists(const entt::registry& registry, entt::entity entity) const { return registry.valid(entity) && (Link ? Owner : Type)->Has(registry, entity); }
	};

	/** False if one of them has another value than the main one. */
	bool HasSameValue(entt::registry& registry, const Entities& entities, const FieldPlace& place);
	bool HasValue(entt::registry& registry, const Entities& entities, const FieldPlace& place, const StoredValue& value);

	/** All of them get the value. */
	void SetValue(entt::registry& registry, const Entities& entities, const FieldPlace& place, const StoredValue& value);

	// ----- Defaults -----

	/**
	 * What a new component has there. Makes one each time, because a new build of the game can have other defaults.
	 * Nothing for entities, meshes, materials, skies and textures: an empty field is no useful default.
	 */
	std::optional<StoredValue> GetDefault(const FieldPlace& place);

	// ----- Numbers -----

	/** A vector has three, an angle counts in degrees. 0 if the value is no number, or a color, or stands for a name. */
	int CountNumbers(const FieldPlace& place, const VizEngine::FieldValue& value);
	double GetNumber(const FieldPlace& place, const VizEngine::FieldValue& value, int index);
	void SetNumber(const FieldPlace& place, const VizEngine::FieldValue& value, int index, double number);

	bool HasSameNumber(entt::registry& registry, const Entities& entities, const FieldPlace& place, int index);

	/**
	 * From the moment when the mouse takes a number until it lets go. Remembers the values from before,
	 * because the entities have to keep their distances, also if one of them was at the end of the range for a while.
	 */
	class NumberChange
	{
	public:
		void Begin(entt::registry& registry, const Entities& entities, const FieldPlace& place, int index);

		/**
		 * @param number For the main entity
		 * @param isShift The others change by the same amount. Otherwise, they get the same number
		 * @param keepProportions The other numbers of a vector grow by the same factor
		 */
		void Drag(entt::registry& registry, double number, bool isShift, bool keepProportions);

		/** What somebody has typed. Not limited by the range, which is only for the mouse (Chapter 58). */
		void Type(entt::registry& registry, const Calculation& calculation, bool keepProportions);

		/** The values from before. */
		void Cancel(entt::registry& registry);
		void End() { m_Entities.clear(); }

		bool IsActive() const { return !m_Entities.empty(); }

	private:
		void Set(entt::registry& registry, size_t entity, double number, bool keepProportions);
		// The scene can have changed since Begin()
		bool Exists(const entt::registry& registry, size_t entity) const;

		Entities m_Entities;
		std::vector<StoredValue> m_Before;
		FieldPlace m_Place;
		int m_Index = 0;
	};
}
