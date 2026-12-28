// Editor/src/Panels/FilePlace.h
// Chapter 70b: Values of Copies — folder and name of a new file, for the popups that save one.

#pragma once

#include <string>
#include <vector>

namespace Editor
{
	class FilePlace
	{
	public:
		/** @param ending Such as ".prefab" */
		void Open(const std::string& folder, const std::string& name, const std::string& ending);

		/** Two fields and a line for what is wrong, inside of a popup. */
		void Draw();

		/** Such as "assets/prefabs/lamp.prefab". */
		std::string GetPath() const { return m_Folder + "/" + m_Name + m_Ending; }
		bool IsValid() const { return m_Fault.empty(); }  // As a name on every system
		bool Exists() const { return m_Exists; }

	private:
		std::vector<std::string> m_Folders;
		std::string m_Folder;
		std::string m_Name;
		std::string m_Ending;
		std::string m_Fault;
		bool m_Exists = false;
	};
}
