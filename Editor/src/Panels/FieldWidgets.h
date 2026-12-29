// Editor/src/Panels/FieldWidgets.h
// Chapter 70: Inspector — a widget for each type of field, for one or several entities.
// Chapter 70c: Values of Materials — colors with alpha, alpha modes and textures.
// Chapter 70d: Lists and Prefab References — lists, prefabs and scenes.
// Chapter 72: Asset Browser — fields and lists take assets that somebody drags.
// Chapter 72g: Materials — pictures of assets.

#pragma once

#include "Core/FieldEditing.h"
#include "Picker.h"

#include <VizEngine/Core/Scene.h>

#include <functional>
#include <string>

namespace Editor
{
	struct FieldOptions
	{
		bool ShiftTogether = true;
		bool KeepProportions = false;
		bool ColorAxes = true;
		int Digits = 3;
		bool Pictures = true;  // Of assets, in the fields and in their lists (Chapter 72g)
	};

	/** The end of a text that is too long, after three dots. Not wider than this. */
	std::string FitEnd(const std::string& text, float width);

	class FieldWidgets
	{
	public:
		/** Selects the entity that a field points to. */
		std::function<void(entt::entity)> Show;

		PictureSource GetPicture;  // Chapter 72g

		/** Before the first field of a frame. Ends a change whose widget has lost the mouse or the keyboard, or is gone. */
		void Begin(VizEngine::Scene& scene, const FieldOptions& options);

		/**
		 * As wide as the next item of ImGui, without a label.
		 * @param entities The first one is the main one. If the others have another value, there is a dash
		 */
		void Draw(const Entities& entities, const FieldPlace& place);

		/** The scene is a new one, so a change that has begun belongs to nobody. */
		void Forget();

	private:
		// One for each type in FieldValue
		void DrawValue(float* value);
		void DrawValue(int* value);
		void DrawValue(bool* value);
		void DrawValue(std::string* value);
		void DrawValue(glm::vec3* value);
		void DrawValue(entt::entity* value);
		void DrawValue(VizEngine::MessageName* value);
		void DrawValue(glm::vec4* value);
		void DrawValue(VizEngine::Material::AlphaMode* value);
		void DrawValue(VizEngine::SceneLink* value);
		template <typename Asset> void DrawValue(std::shared_ptr<Asset>* value);
		template <typename Element> void DrawValue(std::vector<Element>* list);  // Only the line with the count (Chapter 70d)

		void DrawPicture(const std::string& id, AssetKind kind);  // Chapter 72g
		void DrawNumber(int index, float width);
		void StartChange(unsigned int id, int index, bool isTyping);
		void EndChange();
		void SetAll(const StoredValue& value);

		// Only while the fields are drawn
		VizEngine::Scene* m_Scene = nullptr;
		const FieldOptions* m_Options = nullptr;
		const Entities* m_Entities = nullptr;
		FieldPlace m_Place;
		bool m_IsMixed = false;

		NumberChange m_Change;
		unsigned int m_ActiveID = 0;  // The widget with the change
		bool m_IsTyping = false;
		bool m_KeepsProportions = false;
		char m_Typed[64] = "";
		std::string m_TypedBefore;

		Picker m_Picker;
	};
}
