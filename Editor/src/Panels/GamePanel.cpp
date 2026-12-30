// Editor/src/Panels/GamePanel.cpp

#define IMGUI_DEFINE_MATH_OPERATORS  // For + with ImVec2
#include "GamePanel.h"
#include "Commands.h"
#include "Icons.h"
#include "PanelWindow.h"
#include "ViewportPanel.h"

#include <VizEngine/Core/Components.h>
#include <VizEngine/Core/Input.h>
#include <VizEngine/Core/Paths.h>
#include <VizEngine/Engine.h>
#include <VizEngine/OpenGL/Texture.h>

#include <imgui.h>
#include <imgui_internal.h>  // Items without keyboard

#include <algorithm>

namespace Editor
{
	using VizEngine::Engine;

	void GamePanel::Create()
	{
		m_View = &Engine::Get().AddView(Name, 0, 0);  // Draw() knows the size
	}

	void GamePanel::Update(const VizEngine::Scene& scene)
	{
		const entt::entity camera = scene.GetActiveCamera();
		m_HasCamera = scene.GetRegistry().valid(camera) && scene.GetRegistry().all_of<VizEngine::WorldTransform, VizEngine::CameraLens>(camera);
		if (m_IsVisible && m_HasCamera)
			m_View->ActiveCamera = scene.GetCamera(camera, static_cast<float>(m_View->Width) / m_View->Height);
	}

	GameScreen GamePanel::GetScreen() const
	{
		const std::vector<GameScreen>& screens = GetGameScreens();
		const GameScreen& screen = screens[std::clamp(Options.Screen, 0, static_cast<int>(screens.size()) - 1)];
		if (screen.Name != ProjectScreen) return screen;
		const VizEngine::ProjectWindow& window = VizEngine::Paths::GetProject().Window;  // Chapter 73
		return { screen.Name, window.Width, window.Height, true };
	}

	VizEngine::GameArea GamePanel::GetArea() const
	{
		if (!m_IsVisible) return {};  // Without a size, so nobody sees the text of the game
		// A captured cursor has no place, and belongs to the game wherever it was
		const bool hasMouse = HasInput() && (m_HasMouse || VizEngine::Input::IsCursorCaptured());
		return { m_Place.Corner.x, m_Place.Corner.y, m_Place.Size.x, m_Place.Size.y, HasInput(), hasMouse };
	}

	void GamePanel::Draw(bool& isOpen, bool isPlaying, bool isWhole, const std::string& freeKeys, const ViewportOptions& numbers)
	{
		m_IsPlaying = isPlaying;
		m_IsVisible = m_HasMouse = false;
		if (!isOpen)
		{
			m_IsTaken = false;
			return;
		}

		if (m_WantsFocus)
			ImGui::SetNextWindowFocus();  // Also brings its tab to the front
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
		const bool isShown = BeginPanel(Name, isOpen, isWhole, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
		ImGui::PopStyleVar();
		if (!m_WantsFocus && !ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows))
		{
			// For ImGui, a captured cursor is nowhere, so a shot is a click next to all panels
			if (HasInput() && VizEngine::Input::IsCursorCaptured() && !ImGui::GetTopMostPopupModal())
				ImGui::SetWindowFocus();
			else
				m_IsTaken = false;
		}
		m_WantsFocus = false;
		if (isShown)
		{
			DrawTools(freeKeys);
			const ImVec2 corner = ImGui::GetCursorScreenPos();
			const ImVec2 size = ImGui::GetContentRegionAvail();
			const ImVec2 pixels = ImGui::GetIO().DisplayFramebufferScale;
			m_Place = PlaceScreen(GetScreen(), { corner.x, corner.y }, { size.x, size.y }, { pixels.x, pixels.y });
			m_View->Width = m_Place.Pixels.x;
			m_View->Height = m_Place.Pixels.y;
			m_IsVisible = m_View->Width > 0 && m_View->Height > 0;

			ImDrawList* list = ImGui::GetWindowDrawList();
			list->AddRectFilled(corner, corner + size, IM_COL32(10, 10, 10, 255));  // The bars
			if (m_IsVisible)
			{
				const ImVec2 place(m_Place.Corner.x, m_Place.Corner.y), end = place + ImVec2(m_Place.Size.x, m_Place.Size.y);
				ImGui::SetCursorScreenPos(place);
				if (m_HasCamera && m_View->Picture)
					Engine::Get().GetUIManager().Image(reinterpret_cast<void*>(static_cast<uintptr_t>(m_View->Picture->GetID())), m_Place.Size.x, m_Place.Size.y);
				else if (!m_HasCamera)
					list->AddText(place + ImGui::GetStyle().FramePadding, ImGui::GetColorU32(ImGuiCol_TextDisabled), "The scene has no camera");

				// All buttons, because a game can need each of them. The press that gives the input to the game is not
				// for the game itself: InputActions blocks it until it is released (Chapter 64)
				ImGui::SetCursorScreenPos(place);
				ImGui::PushItemFlag(ImGuiItemFlags_NoNav, true);
				ImGui::InvisibleButton("Picture", end - place, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);
				ImGui::PopItemFlag();
				if (ImGui::IsItemActivated())
					m_IsTaken = true;
				m_HasMouse = ImGui::IsItemHovered() || ImGui::IsItemActive();

				if (Options.ShowNumbers)
					DrawPictureText(DescribePicture(*m_View, numbers), place);
				if (FrameColor)
					list->AddRect(place, end, ImGui::ColorConvertFloat4ToU32(ImVec4(FrameColor->r, FrameColor->g, FrameColor->b, HasInput() ? 1.0f : 0.35f)),
						0.0f, ImDrawFlags_None, 0.2f * ImGui::GetFontSize());
			}
		}
		ImGui::End();
	}

	void GamePanel::DrawTools(const std::string& freeKeys)
	{
		const ImVec2 padding = 0.5f * ImGui::GetStyle().FramePadding;
		ImGui::SetCursorPos(ImGui::GetCursorPos() + padding);
		ImGui::PushStyleVarY(ImGuiStyleVar_ItemSpacing, padding.y);

		ImGui::SetNextItemWidth(8.0f * ImGui::GetFontSize());
		const std::vector<GameScreen>& screens = GetGameScreens();
		if (ImGui::BeginCombo("##Screen", GetScreen().Name.c_str(), ImGuiComboFlags_HeightLargest))
		{
			for (int i = 0; i < static_cast<int>(screens.size()); i++)
			{
				if (ImGui::Selectable(screens[i].Name.c_str(), i == Options.Screen))
					Options.Screen = i;
			}
			ImGui::EndCombo();
		}
		ImGui::SetItemTooltip("Shape or size of the screen");
		ImGui::SameLine();
		ImGui::PushStyleColor(ImGuiCol_Button, Options.ShowNumbers ? ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive) : ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
		if (ImGui::Button(Icons::Numbers))
			Options.ShowNumbers = !Options.ShowNumbers;
		ImGui::PopStyleColor();
		ImGui::SetItemTooltip("Numbers over the picture. The options of the viewport say which");

		if (m_IsPlaying)
		{
			ImGui::SameLine();
			ImGui::AlignTextToFramePadding();
			if (HasInput())
				ImGui::TextDisabled("%s", ("The game has keys and mouse. Back to the editor: " + freeKeys).c_str());
			else
				ImGui::TextDisabled("Click on the picture to play");
		}
		ImGui::PopStyleVar();
	}

	void GamePanel::DescribeOptions(VizEngine::FieldFile& file)
	{
		std::vector<std::string> names;
		for (const GameScreen& screen : GetGameScreens())
			names.push_back(screen.Name);
		file.AddGroup("Game View", Options)
			.Choice("At the Start", &GameViewOptions::AtStart, { "Show the Game", "Stay" }).Help("Which panel is in front after Play. The game gets keys and mouse only in its own panel")
			.Choice("Screen", &GameViewOptions::Screen, names).Help("Shape or size of the picture. A size is drawn with all its pixels, and then scaled to the panel")
			.Field("Numbers", &GameViewOptions::ShowNumbers).Help("Over the picture. The options of the viewport say which")
			.Field("Whole Window at the Start", &GameViewOptions::WholeAtStart).Help("Until the game stops");
	}
}
