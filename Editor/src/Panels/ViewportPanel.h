// Editor/src/Panels/ViewportPanel.h
// Chapter 67b: The Editor Program — the scene, seen by the camera of the editor.

#pragma once

#include "Core/EditorCamera.h"

#include <VizEngine/Core/Scene.h>
#include <VizEngine/Renderer/RenderView.h>

#include <string>

namespace Editor
{
	class ViewportPanel
	{
	public:
		static constexpr const char* Name = "Viewport";

		void Create();
		void OnSceneLoaded(VizEngine::Scene& scene, const std::string& path);

		/** Before the picture: move the camera and give it to the view. */
		void Update();

		/** The panel itself. It also notes how large the next picture has to be. */
		void Draw(bool& isOpen);

	private:
		CameraInput ReadInput();

		VizEngine::RenderView* m_View = nullptr;  // Belongs to the engine
		EditorCamera m_Camera;
		std::string m_ScenePath;

		bool m_IsVisible = false;  // Not closed, and not behind another tab
		bool m_IsHovered = false;
		bool m_IsFlying = false;
		bool m_IsShifting = false;
	};
}
