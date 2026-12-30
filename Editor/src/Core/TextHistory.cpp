// Editor/src/Core/TextHistory.cpp

#include "TextHistory.h"
#include "FileChanges.h"

#include <VizEngine/Core/Paths.h>

namespace Editor
{
	static std::string Write(const std::filesystem::path& file, const std::string& text)
	{
		return WriteText(file, text) ? "" : VizEngine::Paths::ToUtf8(file.filename()) + " cannot be written";
	}

	void TextHistory::Add(const std::filesystem::path& file, const std::string& before, const std::string& after)
	{
		m_Steps.resize(m_Done);
		m_Steps.push_back({ file, before, after });
		m_Done++;
	}

	std::string TextHistory::Undo()
	{
		if (!CanUndo()) return "";
		const Step& step = m_Steps[m_Done - 1];
		std::string fault = Write(step.File, step.Before);
		if (fault.empty()) m_Done--;
		return fault;
	}

	std::string TextHistory::Redo()
	{
		if (!CanRedo()) return "";
		const Step& step = m_Steps[m_Done];
		std::string fault = Write(step.File, step.After);
		if (fault.empty()) m_Done++;
		return fault;
	}

	void TextHistory::Clear()
	{
		m_Steps.clear();
		m_Done = 0;
	}
}
