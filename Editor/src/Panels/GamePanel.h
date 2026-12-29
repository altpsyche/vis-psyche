// Editor/src/Panels/GamePanel.h
// Chapter 71g: Game View — the picture of the game's own camera, and the place where the game gets its input.

#pragma once

#include "Core/GameScreen.h"

#include <VizEngine/Core/FieldFile.h>
#include <VizEngine/Core/Scene.h>
#include <VizEngine/GUI/UIManager.h>
#include <VizEngine/Renderer/RenderView.h>

#include <functional>
#include <optional>
#include <string>

namespace Editor
{
	struct ViewportOptions;

	struct GameViewOptions
	{
		enum StartChoice { ShowGame, Stay };
		int AtStart = ShowGame;
		int Screen = 0;             // In GetGameScreens()
		bool ShowNumbers = false;
		bool WholeAtStart = false;
	};

	class GamePanel
	{
	public:
		GameViewOptions Options;
		std::optional<glm::vec3> FrameColor;  // While the game plays

		static constexpr const char* Name = "Game";

		void Create();

		/** After Scene::UpdateWorldTransforms(). */
		void Update(const VizEngine::Scene& scene);

		/**
		 * @param isPlaying Otherwise nobody needs the input
		 * @param isWhole It fills the window
		 * @param freeKeys The keys of the command that gives the input back
		 * @param numbers Which numbers the overlay has. The same as in the viewport
		 */
		void Draw(bool& isOpen, bool isPlaying, bool isWhole, const std::string& freeKeys, const ViewportOptions& numbers);

		// The game has it since the start or a click on the picture, until another panel or ReleaseInput() takes it
		void TakeInput() { m_WantsFocus = m_IsTaken = true; }
		void ReleaseInput() { m_WantsFocus = m_IsTaken = false; }
		bool HasInput() const { return m_IsTaken && m_IsPlaying; }

		bool IsVisible() const { return m_IsVisible; }

		/** For UIManager. */
		VizEngine::GameArea GetArea() const;

		const GameScreen& GetScreen() const;
		void DescribeOptions(VizEngine::FieldFile& file);

	private:
		void DrawTools(const std::string& freeKeys);

		VizEngine::RenderView* m_View = nullptr;  // Belongs to the engine
		ScreenPlace m_Place;
		bool m_IsVisible = false;
		bool m_HasCamera = false;
		bool m_IsPlaying = false;
		bool m_IsTaken = false;     // Stays while the game is held
		bool m_WantsFocus = false;  // In the next frame
		bool m_HasMouse = false;    // On the picture, or pressed there
	};
}
