// Editor/src/AboutWindow.h
// Chapter 73e: Versions and Tools — what this program is, for reports and for the licenses.

#pragma once

#include "Commands.h"
#include "Core/SystemReport.h"

#include <string>
#include <vector>

namespace Editor
{
	class AboutWindow
	{
	public:
		/** The menu "Help". */
		void AddCommands(std::vector<Command>& commands);

		void Open();

		/** In each frame, also while the window is closed. */
		void Draw();

	private:
		bool m_WantsOpen = false;
		std::string m_Report;
		std::vector<License> m_Licenses;
		size_t m_License = 0;
	};
}
