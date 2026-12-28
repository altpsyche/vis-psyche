// Editor/src/Panels/NamePopup.h
// Chapter 67d: Themes and Layouts — asks for the name of a new file.

#pragma once

#include "Core/NamedFiles.h"

#include <string>

namespace Editor
{
	class NamePopup
	{
	public:
		/** @param title Also the ID, so each popup needs its own */
		explicit NamePopup(const char* title) : m_Title(title) {}

		void Open(const std::string& name)
		{
			m_Name = name;
			m_IsNew = true;
		}

		/** Call it in each frame. @return True once, when the user has chosen a name that the files allow */
		bool Draw(const NamedFiles& files);
		const std::string& GetName() const { return m_Name; }

	private:
		const char* m_Title;
		std::string m_Name;
		bool m_IsNew = false;
	};
}
