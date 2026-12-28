// Editor/src/Panels/ViewportPanel.h
// Chapter 67b: The Editor Program — the scene, seen by the camera of the editor.
// Chapter 67c: Preferences — options, an overlay, and the camera returns to where it was in each scene.
// Chapter 67e: Scene Documents — a new scene has no path.
// Chapter 69: Scene Hierarchy — the selected entity has an outline.

#pragma once

#include "Core/EditorCamera.h"

#include <VizEngine/Core/Scene.h>
#include <VizEngine/Renderer/RenderView.h>

#include <string>

namespace Editor
{
	// Chapter 67c
	struct ViewportOptions
	{
		int Resolution = 100;  // Percent
		bool ShowShapes = true;
		bool ShowOverlay = false;
		bool ShowFrameTime = true;  // The lines of the overlay
		bool ShowGPUTime = true;
		bool ShowSize = true;
		bool ShowCamera = true;
	};

	class ViewportPanel
	{
	public:
		ViewportOptions Options;

		static constexpr const char* Name = "Viewport";

		void Create();
		void OnSceneLoaded(VizEngine::Scene& scene, const std::string& path);

		/** Before the picture: move the camera and give it to the view. The selected entity gets the outline (Chapter 69). */
		void Update(entt::entity selected);

		/** The panel itself. It also notes how large the next picture has to be. */
		void Draw(bool& isOpen);

		// Chapter 67c
		void DescribeOptions(VizEngine::FieldFile& file);
		void SavePlace();  // Of the camera, in the scene that is open
		void GoToSceneCamera(VizEngine::Scene& scene);
		bool IsMoving() const { return m_Camera.IsMoving(); }

		// Chapter 67e
		const CameraPlace& GetCameraPlace() const { return m_Camera.Place; }
		void SetScenePath(const std::string& path) { m_ScenePath = path; }  // After saving. The camera stays

	private:
		CameraInput ReadInput();
		void DrawOverlay() const;

		VizEngine::RenderView* m_View = nullptr;  // Belongs to the engine
		EditorCamera m_Camera;
		std::string m_ScenePath;

		bool m_IsVisible = false;  // Not closed, and not behind another tab
		bool m_IsHovered = false;
		bool m_IsFlying = false;
		bool m_IsShifting = false;
	};
}
