// Editor/src/Panels/ViewportPanel.h
// Chapter 67b: The Editor Program — the scene, seen by the camera of the editor.
// Chapter 67c: Preferences — options, an overlay, and the camera returns to where it was in each scene.
// Chapter 67e: Scene Documents — a new scene has no path.
// Chapter 69: Scene Hierarchy — the selected entity has an outline.
// Chapter 71: Selecting in the Viewport — clicks, a rectangle, a list, focus, and turning around the selection.
// Chapter 71b: Viewport Helpers — shapes, icons and a grid.
// Chapter 71c: Hiding and Locking — leaves out what is hidden, and has more numbers.
// Chapter 71d: Gizmos — a toolbar, and handles that move, turn and scale what is selected.
// Chapter 71e: Placing — surfaces for the handles, copies, and typed numbers.
// Chapter 71f: Play Mode — a frame around the picture while the game plays.
// Chapter 71g: Game View — a small picture of the selected camera, and it can fill the window.
// Chapter 72: Asset Browser — takes models, prefabs, materials and skies that somebody drops.
// Chapter 72c: Thumbnails — gives its camera to the picture of a saved scene.
// Chapter 72d: Changing Files — RenameScene.
// Chapter 72e: Importing Files — Place.

#pragma once

#include "Core/AssetPlacing.h"
#include "Core/EditorCamera.h"
#include "Core/Gizmo.h"
#include "Core/Picking.h"
#include "Core/SceneEditing.h"
#include "Core/Theme.h"
#include "Core/ViewportIcons.h"
#include "Core/Visibility.h"

#include <VizEngine/Core/Scene.h>
#include <VizEngine/Renderer/RenderView.h>

#include <functional>
#include <optional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

struct ImVec2;

namespace Editor
{
	struct Command;

	// Chapter 67c
	struct ViewportOptions
	{
		int Resolution = 100;  // Percent
		bool ShowShapes = false;  // Of everything. The selected ones always have them (Chapter 71b)
		bool ShowOverlay = false;
		bool ShowFrameTime = true;  // The lines of the overlay
		bool ShowGPUTime = true;
		bool ShowSize = true;
		bool ShowCamera = true;
		bool ShowDrawn = true;      // Chapter 71c
		bool ShowObjects = true;
		bool ShowSelection = true;
		bool ShowPreview = true;    // Chapter 71g
		int PreviewSize = 30;       // Percent of the width
	};

	/** The lines of the overlay that every view has, and a dark ground for them (Chapter 71g). */
	std::string DescribePicture(const VizEngine::RenderView& view, const ViewportOptions& lines);
	void DrawPictureText(std::string text, const ImVec2& place);

	// Chapter 71
	struct SelectingOptions
	{
		bool PartsAtOnce = false;
		bool ShowPointed = false;
		float OutlineWidth = 2.0f;    // Pixels
		float HiddenOpacity = 0.3f;   // Behind other objects
		int Reach = 3;                // Pixels around the mouse
	};

	// Chapter 71b
	struct GridOptions
	{
		bool Show = true;
		float Step = 1.0f;
		int LinesPerStep = 10;
		float Height = 0.0f;
		float Opacity = 0.6f;
		float Distance = 100.0f;
	};

	class ViewportPanel
	{
	public:
		ViewportOptions Options;
		SelectingOptions Selecting;  // Chapter 71
		IconOptions Icons;           // Chapter 71b
		GridOptions Grid;
		Gizmo Handles;               // Chapter 71d
		std::optional<glm::vec3> FrameColor;  // Chapter 71f
		float PreviewRatio = 16.0f / 9.0f;    // Chapter 71g
		std::function<void(const EditResult&)> OnDropped;  // Chapter 72
		bool CanAddAssets = true;             // Not while the game plays

		// Chapter 72e
		bool IsHovered() const { return m_IsVisible && m_IsHovered; }
		/** As if the asset had been dropped there. @param mouse In the window */
		void Place(VizEngine::Scene& scene, const std::string& id, const glm::vec2& mouse);

		static constexpr const char* Name = "Viewport";

		/**
		 * @param editing For copies while dragging (Chapter 71e)
		 * @param showFault Tells the user why something is impossible
		 */
		void Create(const EditingOptions& editing, std::function<void(const std::string&)> showFault);
		void OnSceneLoaded(VizEngine::Scene& scene, const std::string& path);

		/**
		 * Before the picture: move the camera and give it to the view. What is selected gets the outline (Chapter 69).
		 * @return True if a click has changed the selection (Chapter 71)
		 */
		bool Update(VizEngine::Scene& scene, Selection& selection, const Theme& theme);

		/** After Scene::UpdateWorldTransforms(): shapes, icons and the grid for the next picture (Chapter 71b), without what is hidden. */
		void AddHelpers(const VizEngine::Scene& scene, const Visibility& visibility, const Theme& theme);

		/** The panel itself. It also notes how large the next picture has to be. */
		void Draw(bool& isOpen, bool isWhole, VizEngine::Scene& scene, Selection& selection, Visibility& visibility,
			const std::vector<Command>& commands, const Theme& theme);

		/** nullptr if nobody sees it (Chapter 71c). */
		const VizEngine::RenderView* GetView() const { return m_IsVisible ? m_View : nullptr; }

		// Chapter 71
		void Focus(const VizEngine::Scene& scene, const std::vector<entt::entity>& entities);
		void ForgetEntities();  // The scene is another one now

		// Chapter 67c
		void DescribeOptions(VizEngine::FieldFile& file);
		void SavePlace();  // Of the camera, in the scene that is open
		/** Another scene than the open one got a new path (Chapter 72d). */
		static void RenameScene(const std::string& path, const std::string& newPath);
		void GoToSceneCamera(VizEngine::Scene& scene);
		bool IsMoving() const { return m_Camera.IsMoving() || m_View->IsWaiting(); }
		bool NeedsCursor() const { return m_IsFlying || m_IsShifting || m_IsOrbiting; }  // Chapter 71g
		bool IsVisible() const { return m_IsVisible; }

		// Chapter 67e
		const CameraPlace& GetCameraPlace() const { return m_Camera.Place; }
		VizEngine::Camera GetCamera(float ratio) const { return m_Camera.GetCamera(ratio); }  // Chapter 72c
		void SetScenePath(const std::string& path) { m_ScenePath = path; }  // After saving. The camera stays

	private:
		CameraInput ReadInput(const VizEngine::Scene& scene, const Selection& selection);
		void DrawOverlay(const VizEngine::Scene& scene, const ImVec2& place) const;
		void DrawIsolation(const ImVec2& corner, const ImVec2& size, Visibility& visibility);  // Chapter 71c
		void UpdateIcons(const VizEngine::Scene& scene, const Theme& theme);  // Chapter 71b
		void UpdatePreview(const VizEngine::Scene& scene);  // Chapter 71g
		void DrawPreview(const ImVec2& corner, const ImVec2& size) const;

		VizEngine::RenderView* m_View = nullptr;  // Belongs to the engine
		EditorCamera m_Camera;
		std::string m_ScenePath;
		bool m_IsWhole = false;  // Chapter 71g
		VizEngine::RenderView* m_Preview = nullptr;
		std::string m_PreviewName;  // Of the camera. Empty: nothing to show

		bool m_IsVisible = false;  // Not closed, and not behind another tab
		bool m_IsHovered = false;
		bool m_IsFlying = false;
		bool m_IsShifting = false;

		// Chapter 71
		enum class Reason { None, Click, Rectangle, List, Pointed };
		void HandleMouse(const VizEngine::Scene& scene, const Selection& selection, const ImVec2& corner, const ImVec2& size);
		void DrawList(VizEngine::Scene& scene, Selection& selection);
		void Ask(Reason reason, const VizEngine::PickArea& area, glm::ivec2 pixel);
		bool ApplyAnswer(VizEngine::Scene& scene, Selection& selection);

		bool m_IsOrbiting = false;
		bool m_WasOrbiting = false;  // Then letting go of the button is no click
		Reason m_Reason = Reason::None;  // Of the question that is on its way
		glm::ivec2 m_Pixel = glm::ivec2(0);
		PickMode m_Mode = PickMode::Replace;
		std::vector<entt::entity> m_List;
		bool m_OpenList = false;
		bool m_WasListUsed = false;
		entt::entity m_Pointed = entt::null;

		// Chapter 71b
		std::set<std::string> m_Letters;  // In the image of the icons
		std::map<std::string, glm::vec4> m_IconAreas;

		// Chapter 71d
		GizmoView GetGizmoView() const;
		void DrawTools(const std::vector<Command>& commands);
		void DrawHandles(const Theme& theme) const;
		glm::vec2 m_Corner = glm::vec2(0.0f);  // Of the picture, in the last frame
		glm::vec2 m_Size = glm::vec2(1.0f);
		std::optional<GizmoHandle> m_PointedHandle;
		bool m_WasDragging = false;  // Then letting go of the button is no click

		// Chapter 71e
		bool UpdateCopy(VizEngine::Scene& scene, Selection& selection);
		void UpdateDrag(VizEngine::Scene& scene, const Selection& selection);
		void ReadTyping();
		const EditingOptions* m_Editing = nullptr;
		std::function<void(const std::string&)> m_ShowFault;
		bool m_WantsCopy = false;                   // Shift was down, and the mouse has not moved yet
		std::vector<VizEngine::UUID> m_Originals;   // What was selected before the copies

		// Chapter 72
		void TakeAsset(VizEngine::Scene& scene);
		void TakeMaterial(VizEngine::Scene& scene, const std::string& id, bool isDropped);
		DraggedObject m_Object;
		bool m_IsAssetHere = false;  // Over the picture, in this frame
	};
}
