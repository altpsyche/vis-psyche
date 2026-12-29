// Editor/src/Core/History.h
// Chapter 70e: Undo System — every step back to an earlier state of the scene, and forward again.
// Chapter 72d: Changing Files — all steps follow when a file gets another name.

#pragma once

#include "AssetFiles.h"
#include "Selection.h"

#include <VizEngine/Core/FieldFile.h>
#include <VizEngine/Core/SceneChanges.h>
#include <VizEngine/Core/SceneRuntime.h>

#include <map>
#include <string>
#include <utility>
#include <vector>

namespace Editor
{
	struct HistoryOptions
	{
		int MaxSteps = 200;
		bool NewestFirst = false;
		bool ShowTime = false;
	};

	/** The part of a text that has changed: from the first to the last letter that is different. */
	struct TextChange
	{
		size_t Begin = 0;
		std::string Before;
		std::string After;
	};
	TextChange FindChange(const std::string& before, const std::string& after);

	struct HistoryStep
	{
		std::string Name;  // Such as "Range of Glow"
		std::string Time;  // Such as 14:05
		TextChange Scene;

		// By path, the whole text before and after. They are small
		using Texts = std::map<std::string, std::pair<std::string, std::string>>;
		Texts Materials;   // Values of material files and of materials inside of prefabs
		Texts Files;       // Prefab files that the step has written

		Selection Before;
		Selection After;
	};

	/**
	 * Compares the scene before and after each action. So an action does not have to know how to go back,
	 * and none can be forgotten.
	 */
	class History
	{
	public:
		HistoryOptions Options;

		explicit History(VizEngine::SceneRuntime& runtime) : m_Runtime(runtime) {}

		/** Another scene is open. */
		void Clear(const std::string& text);

		/** Before an action writes this prefab file. Then the step can bring the old one back. */
		void WillWrite(const std::string& path);

		/**
		 * After an action, and from time to time.
		 * @param text The scene as it is now
		 * @param isAction The user has done something. Otherwise, a change belongs to the last step
		 * @param name Empty: made from what has changed
		 * @return True if there is a new step
		 */
		bool Look(const std::string& text, const Selection& selection, bool isAction, const std::string& name = "");

		/** Go back or forward until this number of steps is done. The runtime loads the scene before the next frame. */
		void GoTo(size_t count);

		/** After GoTo(), until the scene is there. */
		bool IsRestoring() const { return m_IsRestoring; }

		/** The same state again: after GoTo(), or after a new build of the game. Its text can be another one now, with new fields. */
		void OnSceneRestored(const std::string& text, Selection& selection);

		/**
		 * After files got other names. The steps stay, with the new names in them, and the runtime loads the scene again (Chapter 72d).
		 * @param path Of the scene. Empty if its own file is gone
		 */
		void Rename(const NewNames& names, const std::string& path);

		const std::vector<HistoryStep>& GetSteps() const { return m_Steps; }
		size_t GetDone() const { return m_Done; }  // The others are undone
		size_t GetBytes() const;
		const std::string& GetPath() const { return m_Path; }  // Of the scene

		void DescribeOptions(VizEngine::FieldFile& file);

	private:
		VizEngine::SceneRuntime& m_Runtime;
		std::vector<HistoryStep> m_Steps;
		size_t m_Done = 0;
		std::string m_Path;

		// Two texts, because the differences only fit to the one that they were made from
		std::string m_Text;  // Of the current state, as its step knows it
		std::string m_Seen;  // What the scene looked like at the last time

		std::map<std::string, std::string> m_Materials;  // As in Assets::GetMaterialTexts()
		std::map<std::string, std::string> m_Written;    // From WillWrite()
		Selection m_Selection;
		bool m_IsRestoring = false;
		bool m_CanAdd = false;  // The last step is the last thing that has happened
	};

	/** A few words for a step, such as "Range of Glow" or "Deleted 3 entities". */
	std::string DescribeChanges(const std::vector<VizEngine::SceneChange>& changes);
}
