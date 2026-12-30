// Editor/src/StartScreen.h
// Chapter 72i: Creating and Opening Projects — the list of projects, and the window for a new one.
// Chapter 73e: Versions and Tools — asks before a project of another version is opened, and says which programs are missing.

#pragma once

#include "AboutWindow.h"
#include "Appearance.h"
#include "Core/IdleTimer.h"
#include "Core/ProjectList.h"
#include "Core/ProjectTemplates.h"
#include "Core/ToolCheck.h"
#include "Panels/FileDialog.h"

#include <VizEngine/Application.h>
#include <VizEngine/Core/Paths.h>
#include <VizEngine/OpenGL/Texture.h>

#include <atomic>
#include <filesystem>
#include <future>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace Editor
{
	/** Where the list has the picture of a project. @param file The project file, complete */
	std::filesystem::path GetProjectPicture(const std::string& file);
	std::filesystem::path GetProjectListFile();

	/**
	 * What the editor shows without a project. It never opens one itself: a program has one project, from its start to its end.
	 * So it ends, and the program starts again with the project that was chosen.
	 */
	class StartScreen : public VizEngine::Application
	{
	public:
		static constexpr const char* Argument = "--projects";  // Show the list, whatever the options say

		/**
		 * @param next What the program opens after this window
		 * @param message Why a project could not be opened. Can be empty
		 * @param question A project that was made for another version, see ProjectList::NeedsAnswer(). Can be empty (Chapter 73e)
		 */
		StartScreen(std::optional<std::string>& next, std::string message, std::string question);
		~StartScreen() { m_IsStopped = true; }

		void OnCreate() override;
		void OnEvent(VizEngine::Event& event) override;
		void OnImGuiRender() override;
		void OnDestroy() override;

	private:
		void Open(const std::string& file);
		void Add(const std::vector<std::string>& paths);
		void TakeFound();

		void DrawTop();
		void DrawProjects();
		void DrawProject(const KnownProject& project);
		void DrawMenu(const KnownProject& project);
		void DrawBottom();
		void DrawNewProject();
		void DrawMessage();

		// Chapter 73e
		void DrawTools();
		void DrawVersionQuestion();

		std::optional<std::string>& m_Next;
		std::string m_Message;
		bool m_IsMessageNew = true;

		ProjectList m_List{ GetProjectListFile() };
		std::string m_Selected;
		std::map<std::string, std::shared_ptr<VizEngine::Texture>> m_Pictures;  // Null: there is none
		ImGuiTextFilter m_Search;
		std::function<void()> m_Then;  // After the list, because it can change it

		// The window for a new project
		bool m_IsNew = false;
		std::string m_Name;
		std::string m_Place;  // The folder of the project goes in there
		std::vector<ProjectTemplate> m_Templates;
		size_t m_Template = 0;

		// The dialog can ask for a project, for a place, or for a folder to look in
		enum class Purpose { Project, Place, Search };
		Purpose m_Purpose = Purpose::Project;
		FileDialog m_Dialog{ VizEngine::Paths::GetUserFile(".files.json") };

		// The same look as the editor, from the same file. Nothing here changes it
		VizEngine::FieldFile m_File{ VizEngine::Paths::GetUserFile(".preferences.json") };
		Appearance m_Appearance;
		IdleTimer m_Idle;
		unsigned int m_Hook = 0;

		// Chapter 73e
		std::string m_Question;      // The project that the user is asked about. Empty: none
		bool m_IsQuestionNew = true;
		std::string m_Version;       // Of that project
		BuildOptions m_BuildOptions;
		ToolCheck m_Tools;
		AboutWindow m_About;

		std::atomic<bool> m_IsStopped = false;
		std::future<std::vector<std::string>> m_Found;  // Its destructor waits for the thread, so it comes last
	};
}
