// Editor/src/Panels/ViewportPanel.cpp

#include "ViewportPanel.h"

#include <VizEngine/Core/Components.h>
#include <VizEngine/Core/Input.h>
#include <VizEngine/Core/Paths.h>
#include <VizEngine/Engine.h>
#include <VizEngine/GUI/UIManager.h>
#include <VizEngine/OpenGL/Texture.h>

#define IMGUI_DEFINE_MATH_OPERATORS  // For + with ImVec2
#include <imgui.h>
#include <spdlog/fmt/fmt.h>

namespace Editor
{
	using VizEngine::Engine;
	using VizEngine::Input;

	// Two projects can both have an assets/scenes/main.scene, so the whole path (Chapter 67c)
	static std::string GetPlaceName(const std::string& scene)
	{
		return VizEngine::Paths::ToUtf8(VizEngine::Paths::Resolve(scene));
	}

	void ViewportPanel::Create()
	{
		m_View = &Engine::Get().AddView(Name, 0, 0);  // Draw() knows the size
	}

	void ViewportPanel::OnSceneLoaded(VizEngine::Scene& scene, const std::string& path)
	{
		// After each build of the game, the same scene comes again (Chapter 66e). Then the user wants to stay
		if (!path.empty() && path == m_ScenePath) return;
		SavePlace();
		m_ScenePath = path;
		GoToSceneCamera(scene);

		// Only if the file knows this scene. Otherwise the camera stays where the one of the scene is (Chapter 67c)
		if (path.empty()) return;
		VizEngine::FieldFile file(VizEngine::Paths::GetUserFile(".cameras.json"));
		m_Camera.DescribePlace(file, GetPlaceName(path));
		file.Load();
	}

	void ViewportPanel::SavePlace()
	{
		if (m_ScenePath.empty()) return;
		VizEngine::FieldFile file(VizEngine::Paths::GetUserFile(".cameras.json"));
		m_Camera.DescribePlace(file, GetPlaceName(m_ScenePath));
		file.Save();
	}

	void ViewportPanel::GoToSceneCamera(VizEngine::Scene& scene)
	{
		const entt::entity entity = scene.GetActiveCamera();
		const auto* lens = scene.GetRegistry().valid(entity) ? scene.GetRegistry().try_get<VizEngine::CameraLens>(entity) : nullptr;
		if (!lens) return;
		scene.UpdateWorldTransforms();
		m_Camera.MoveTo(scene.GetCamera(entity, 1.0f), lens->NearPlane, lens->FarPlane);
	}

	void ViewportPanel::Update(entt::entity selected)
	{
		m_View->SelectedObject = selected;

		// Not the time of the game, which can stand still (Chapter 63)
		m_Camera.Update(ReadInput(), Engine::Get().GetClock().GetUnscaledDelta());

		// Without a camera, the engine draws no picture for this view (Chapter 67)
		if (m_IsVisible)
			m_View->ActiveCamera = m_Camera.GetCamera(static_cast<float>(m_View->Width) / m_View->Height);
	}

	CameraInput ViewportPanel::ReadInput()
	{
		// It begins with a press on the picture, and ends when the button is up, wherever the cursor is
		if (m_IsHovered && !m_IsShifting && ImGui::IsMouseClicked(ImGuiMouseButton_Right))
		{
			m_IsFlying = true;
			ImGui::SetWindowFocus(Name);  // Or a text field would get the keys too
		}
		if (m_IsHovered && !m_IsFlying && ImGui::IsMouseClicked(ImGuiMouseButton_Middle))
			m_IsShifting = true;
		m_IsFlying = m_IsFlying && ImGui::IsMouseDown(ImGuiMouseButton_Right);
		m_IsShifting = m_IsShifting && ImGui::IsMouseDown(ImGuiMouseButton_Middle);
		Input::SetCursorCaptured(m_IsFlying || m_IsShifting);

		CameraInput input;
		input.Flying = m_IsFlying;
		if (m_IsFlying)
		{
			const auto axis = [](ImGuiKey negative, ImGuiKey positive)
			{
				return static_cast<float>(ImGui::IsKeyDown(positive)) - static_cast<float>(ImGui::IsKeyDown(negative));
			};
			input.Direction = { axis(ImGuiKey_A, ImGuiKey_D), axis(ImGuiKey_Q, ImGuiKey_E), axis(ImGuiKey_S, ImGuiKey_W) };
			input.Fast = ImGui::IsKeyDown(ImGuiKey_LeftShift);
			input.Turn = Input::GetMouseDelta();
		}
		if (m_IsShifting)
			input.Shift = Input::GetMouseDelta();
		if (m_IsHovered || m_IsFlying)
			input.Wheel = ImGui::GetIO().MouseWheel;
		return input;
	}

	void ViewportPanel::Draw(bool& isOpen)
	{
		m_IsVisible = m_IsHovered = false;
		if (!isOpen) return;

		// The picture goes up to the edge
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
		if (ImGui::Begin(Name, &isOpen, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse))
		{
			// ImGui has its own unit of length. On some systems, it is several pixels
			const ImVec2 size = ImGui::GetContentRegionAvail();
			const ImVec2 pixels = ImGui::GetIO().DisplayFramebufferScale;
			const float resolution = Options.Resolution / 100.0f;  // Chapter 67c
			m_View->Width = static_cast<int>(size.x * pixels.x * resolution);
			m_View->Height = static_cast<int>(size.y * pixels.y * resolution);
			m_IsVisible = m_View->Width > 0 && m_View->Height > 0;

			// It was made for the size of the last frame, and there is none in the first one
			if (m_IsVisible && m_View->Picture)
			{
				Engine::Get().GetUIManager().Image(
					reinterpret_cast<void*>(static_cast<uintptr_t>(m_View->Picture->GetID())), size.x, size.y);
				m_IsHovered = ImGui::IsItemHovered();
			}
			DrawOverlay();
		}
		ImGui::End();
		ImGui::PopStyleVar();
	}

	void ViewportPanel::DrawOverlay() const
	{
		std::string text;
		if (Options.ShowOverlay)
		{
			const float rate = ImGui::GetIO().Framerate;
			const glm::vec3& place = m_Camera.Place.Position;
			if (Options.ShowFrameTime) text += fmt::format("Frame {:.1f} ms, {:.0f} per second\n", 1000.0f / rate, rate);
			if (Options.ShowGPUTime) text += fmt::format("GPU {:.2f} ms\n", m_View->Timer.GetTotalMilliseconds());
			if (Options.ShowSize) text += fmt::format("Picture {} x {}\n", m_View->Width, m_View->Height);
			if (Options.ShowCamera) text += fmt::format("Camera {:.1f}, {:.1f}, {:.1f}\n", place.x, place.y, place.z);
		}
		if (m_IsFlying)
			text += fmt::format("{:.1f} m/s\n", m_Camera.GetSpeed());
		if (text.empty()) return;
		text.pop_back();  // The last end of a line

		// Below the title of the panel, on a dark ground, because the scene can have any color
		const float padding = 0.5f * ImGui::GetFontSize();
		const ImVec2 corner = ImGui::GetWindowPos() + ImVec2(padding, ImGui::GetFrameHeight() + padding);
		const ImVec2 size = ImGui::CalcTextSize(text.c_str());
		ImDrawList* list = ImGui::GetWindowDrawList();
		list->AddRectFilled(corner, corner + size + ImVec2(2.0f * padding, 2.0f * padding), IM_COL32(0, 0, 0, 150), 4.0f);
		list->AddText(corner + ImVec2(padding, padding), IM_COL32_WHITE, text.c_str());
	}

	void ViewportPanel::DescribeOptions(VizEngine::FieldFile& file)
	{
		m_Camera.DescribeOptions(file);
		file.AddGroup("Viewport", Options)
			.Field("Resolution", &ViewportOptions::Resolution, { 50.0f, 100.0f }).Help("Percent. Fewer pixels are faster, but less sharp")
			.Field("Lights and Cameras", &ViewportOptions::ShowShapes).Help("Draw lines for objects without a mesh")
			.Field("Overlay", &ViewportOptions::ShowOverlay).Help("Numbers in the corner of the viewport")
			.Field("Overlay: Frame Time", &ViewportOptions::ShowFrameTime)
			.Field("Overlay: GPU Time", &ViewportOptions::ShowGPUTime).Help("Of the picture of the scene, without the panels")
			.Field("Overlay: Size", &ViewportOptions::ShowSize).Help("Pixels of the picture")
			.Field("Overlay: Camera", &ViewportOptions::ShowCamera).Help("Its place in the scene");
	}
}
