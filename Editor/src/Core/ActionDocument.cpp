// Editor/src/Core/ActionDocument.cpp

#include "ActionDocument.h"
#include "FileChanges.h"

#include <VizEngine/Core/Paths.h>

#include <algorithm>
#include <chrono>
#include <fstream>
#include <iterator>
#include <regex>

namespace fs = std::filesystem;

namespace Editor
{
	using VizEngine::ActionEntry;
	using VizEngine::ActionType;
	using VizEngine::Paths;

	static std::string ReadText(const fs::path& file)
	{
		std::ifstream stream(file, std::ios::binary);
		return std::string(std::istreambuf_iterator<char>(stream), {});
	}

	ActionDocument::ActionDocument(fs::path file, TextHistory& history)
		: m_File(std::move(file)), m_History(history)
	{
		Read();
	}

	void ActionDocument::Read()
	{
		m_Watch = {};
		m_Watch.Add(m_File);
		m_Text = ReadText(m_File);
		m_IsBroken = !VizEngine::ReadInputFile(m_Text, Actions);
		m_Saved = Actions;
	}

	bool ActionDocument::Update()
	{
		if (!m_Watch.HasChanged()) return false;
		const std::string before = m_Text;
		Read();
		if (m_Text == before) return false;
		m_History.Clear();
		return true;
	}

	std::string ActionDocument::Save()
	{
		if (m_IsBroken || !IsChanged()) return "";
		for (ActionEntry& action : Actions)
		{
			for (VizEngine::BindingEntry& binding : action.Bindings)
				std::erase_if(binding.Controls, [](const auto& control) { return control.second.empty(); });
			std::erase_if(action.Bindings, [](const auto& binding) { return binding.Controls.empty(); });
		}
		if (!IsChanged()) return "";

		const std::string text = VizEngine::WriteInputFile(Actions);
		if (!WriteText(m_File, text))
		{
			Actions = m_Saved;
			return Paths::ToUtf8(m_File.filename()) + " cannot be written";
		}
		m_History.Add(m_File, m_Text, text);
		Read();
		return "";
	}

	std::string CheckActionName(const std::vector<ActionEntry>& actions, size_t index, const std::string& name)
	{
		if (name.empty()) return "Give it a name";
		for (size_t i = 0; i < actions.size(); i++)
			if (i != index && actions[i].Name == name) return "There is already an action with the name " + name;
		return "";
	}

	std::map<std::string, std::set<std::string>> FindControlUsers(const std::vector<ActionEntry>& actions)
	{
		std::map<std::string, std::set<std::string>> users;
		for (const ActionEntry& action : actions)
			for (const VizEngine::BindingEntry& binding : action.Bindings)
				for (const auto& [part, control] : binding.Controls) users[control].insert(action.Name);
		return users;
	}

	// =========================================================================
	// The code of the game
	// =========================================================================
	void FindActions(const std::string& line, const CodeLine& place, ActionUses& uses)
	{
		static const std::regex s_Call(R"re(\b(IsPressed|IsHeld|IsReleased|GetAxis|GetVector)\s*\(\s*"([^"]+)"\s*\))re");
		for (std::sregex_iterator i(line.begin(), line.end(), s_Call), end; i != end; ++i)
		{
			const std::string function = (*i)[1];
			const ActionType type = function == "GetAxis" ? ActionType::Axis : function == "GetVector" ? ActionType::Vector : ActionType::Button;
			uses[(*i)[2]].push_back({ place, type });
		}
	}

	bool FitsType(ActionType asked, const std::string& type)
	{
		const auto own = VizEngine::FindActionType(type);
		return own && (*own == asked || (asked == ActionType::Vector && *own == ActionType::Motion));
	}

	static ActionUses SearchActions()
	{
		ActionUses uses;
		for (const fs::path& file : ListCode())
		{
			const std::u8string name = file.lexically_relative(Paths::GetProjectFile().parent_path()).generic_u8string();
			std::ifstream stream(file);
			int number = 0;
			for (std::string line; std::getline(stream, line);)
			{
				number++;
				if (line.find("(\"") != std::string::npos || line.find("( \"") != std::string::npos)  // Much faster than the search below
					FindActions(line, { std::string(name.begin(), name.end()), number }, uses);
			}
		}
		return uses;
	}

	void ActionWatch::Update(double time)
	{
		if (!m_Result.valid())
		{
			if (time >= m_Next) m_Result = std::async(std::launch::async, SearchActions);
			return;
		}
		if (m_Result.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
		m_Uses = m_Result.get();
		m_Next = time + 1.0;
	}
}
