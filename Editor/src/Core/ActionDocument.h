// Editor/src/Core/ActionDocument.h
// Chapter 73b: Editing Actions — assets/input.json while somebody changes it, and what the code of the game asks for.

#pragma once

#include "AssetUsers.h"
#include "TextHistory.h"

#include <VizEngine/Core/FileWatch.h>
#include <VizEngine/Core/InputActions.h>
#include <VizEngine/Core/InputFile.h>

#include <filesystem>
#include <future>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace Editor
{
	/** Each change is in the file at once, and the engine reads it again by itself (Chapter 64). */
	class ActionDocument
	{
	public:
		std::vector<VizEngine::ActionEntry> Actions;  // Change them, and call Save()

		/** @param file It does not have to exist */
		ActionDocument(std::filesystem::path file, TextHistory& history);

		bool IsChanged() const { return Actions != m_Saved; }
		bool IsBroken() const { return m_IsBroken; }  // Then nothing can be changed, or the work of somebody would be gone

		/** Without controls that are still empty. @return What went wrong, or an empty text */
		std::string Save();
		void Read();    // After an undo
		bool Update();  // As ProjectDocument::Update()

	private:
		std::filesystem::path m_File;
		VizEngine::FileWatch m_Watch;
		TextHistory& m_History;
		std::vector<VizEngine::ActionEntry> m_Saved;
		std::string m_Text;
		bool m_IsBroken = false;
	};

	/** @param index The action that gets the name. @return What is wrong with it, or an empty text */
	std::string CheckActionName(const std::vector<VizEngine::ActionEntry>& actions, size_t index, const std::string& name);

	/** Which actions use each control. */
	std::map<std::string, std::set<std::string>> FindControlUsers(const std::vector<VizEngine::ActionEntry>& actions);

	struct ActionUse
	{
		CodeLine Line;
		VizEngine::ActionType Type = VizEngine::ActionType::Button;  // What this function works with

		bool operator==(const ActionUse&) const = default;
	};
	using ActionUses = std::map<std::string, std::vector<ActionUse>>;  // By the name of the action

	/** Such as IsPressed("Jump"). A name that is in a variable is not found. */
	void FindActions(const std::string& line, const CodeLine& place, ActionUses& uses);

	/** GetVector() also works with a motion. */
	bool FitsType(VizEngine::ActionType asked, const std::string& type);

	/** Searches the code again and again, in a thread of its own. */
	class ActionWatch
	{
	public:
		void Update(double time);  // Once per frame while somebody is interested
		const ActionUses& Get() const { return m_Uses; }

	private:
		ActionUses m_Uses;
		double m_Next = 0.0;
		std::future<ActionUses> m_Result;  // Its destructor waits for the thread
	};
}
