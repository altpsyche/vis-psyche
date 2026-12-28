// Editor/src/Panels/ViewportPanel.cpp

#include "ViewportPanel.h"

#include <VizEngine/Core/Components.h>
#include <VizEngine/Core/Input.h>
#include <VizEngine/Engine.h>
#include <VizEngine/GUI/UIManager.h>
#include <VizEngine/OpenGL/Texture.h>

#include <imgui.h>

namespace Editor
{
	using VizEngine::Engine;
	using VizEngine::Input;

	void ViewportPanel::Create()
	{
		m_View = &Engine::Get().AddView(Name, 0, 0);  // Draw() knows the size
	}

	void ViewportPanel::OnSceneLoaded(VizEngine::Scene& scene, const std::string& path)
	{
		// After each build of the game, the same scene comes again (Chapter 66e). Then the user wants to stay
		if (path == m_ScenePath) return;
		m_ScenePath = path;

		const entt::entity entity = scene.GetActiveCamera();
		const auto* lens = scene.GetRegistry().valid(entity) ? scene.GetRegistry().try_get<VizEngine::CameraLens>(entity) : nullptr;
		if (!lens) return;
		scene.UpdateWorldTransforms();
		m_Camera.MoveTo(scene.GetCamera(entity, 1.0f), lens->NearPlane, lens->FarPlane);
	}

	void ViewportPanel::Update()
	{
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
			m_View->Width = static_cast<int>(size.x * pixels.x);
			m_View->Height = static_cast<int>(size.y * pixels.y);
			m_IsVisible = m_View->Width > 0 && m_View->Height > 0;

			// It was made for the size of the last frame, and there is none in the first one
			if (m_IsVisible && m_View->Picture)
			{
				Engine::Get().GetUIManager().Image(
					reinterpret_cast<void*>(static_cast<uintptr_t>(m_View->Picture->GetID())), size.x, size.y);
				m_IsHovered = ImGui::IsItemHovered();
			}
			if (m_IsFlying)
			{
				ImGui::SetCursorPos(ImVec2(10.0f, ImGui::GetFrameHeight() + 10.0f));
				ImGui::Text("%.1f m/s", m_Camera.GetSpeed());
			}
		}
		ImGui::End();
		ImGui::PopStyleVar();
	}
}
