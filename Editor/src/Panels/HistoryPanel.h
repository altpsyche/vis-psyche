// Editor/src/Panels/HistoryPanel.h
// Chapter 70e: Undo System — all steps as a list. A click goes there.

#pragma once

#include "SceneFiles.h"

namespace Editor
{
	class HistoryPanel
	{
	public:
		static constexpr const char* Name = "History";

		void Draw(bool& isOpen, SceneFiles& files);

	private:
		void DrawLine(SceneFiles& files, size_t count);

		size_t m_Shown = 0;  // The current step of the last frame. The list scrolls when it changes
	};
}
