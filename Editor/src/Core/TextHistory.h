// Editor/src/Core/TextHistory.h
// Chapter 73: Project Settings — steps back for small files that the editor writes at once.

#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace Editor
{
	/** Has nothing to do with the History of the scene (Chapter 70e). It keeps whole texts, because these files are small. */
	class TextHistory
	{
	public:
		/** After somebody has written the file. What was undone is gone then. */
		void Add(const std::filesystem::path& file, const std::string& before, const std::string& after);

		bool CanUndo() const { return m_Done > 0; }
		bool CanRedo() const { return m_Done < m_Steps.size(); }

		/** Writes the file of the step. @return What went wrong, or an empty text */
		std::string Undo();
		std::string Redo();

		/** Another program has written one of the files. An old text would delete its work. */
		void Clear();

	private:
		struct Step
		{
			std::filesystem::path File;
			std::string Before;
			std::string After;
		};
		std::vector<Step> m_Steps;
		size_t m_Done = 0;
	};
}
