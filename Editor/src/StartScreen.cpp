// Editor/src/StartScreen.cpp

#define IMGUI_DEFINE_MATH_OPERATORS  // For + with ImVec2
#include "StartScreen.h"
#include "Core/FolderList.h"
#include "Core/NamedFiles.h"
#include "Core/PictureFolder.h"
#include "Core/ProjectVersion.h"
#include "Icons.h"
#include "Panels/AssetPicture.h"

#include <VizEngine/Engine.h>
#include <VizEngine/Events/ApplicationEvent.h>
#include <VizEngine/GUI/UIManager.h>

#include <imgui.h>
#include <imgui_internal.h>  // The hook

#include <algorithm>
#include <fstream>
#include <iterator>
#include <utility>

namespace fs = std::filesystem;

namespace Editor
{
	using VizEngine::Engine;
	using VizEngine::Paths;

	static constexpr const char* s_NewTitle = "New Project";
	static constexpr const char* s_VersionTitle = "Another Version";  // Chapter 73e

	fs::path GetProjectPicture(const std::string& file) { return GetPictureFile(NamedFiles::GetUserFolder("projects"), file, ""); }
	fs::path GetProjectListFile() { return Paths::GetUserFile(".projects.json"); }

	static ImVec4 ToColor(const glm::vec3& color) { return ImVec4(color.r, color.g, color.b, 1.0f); }

	StartScreen::StartScreen(std::optional<std::string>& next, std::string message, std::string question)
		: m_Next(next), m_Message(std::move(message)), m_Question(std::move(question)),
		m_Tools(NamedFiles::GetUserFolder("tools"), FindPackage(Paths::GetProgramFile()))
	{
	}

	void StartScreen::OnCreate()
	{
		IMGUI_CHECKVERSION();
		ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
		ImGui::GetIO().IniFilename = nullptr;  // It is the one of the editor, and we have no panels
		m_Appearance.LoadFonts();
		m_Appearance.DescribeOptions(m_File);
		m_Idle.DescribeOptions(m_File);
		DescribeBuildOptions(m_File, m_BuildOptions);  // Chapter 73e
		m_File.Read();
		m_File.Clamp();
		m_Tools.Start(m_BuildOptions);

		// Between two frames, as in the editor (Chapter 67d)
		ImGuiContextHook hook;
		hook.Type = ImGuiContextHookType_NewFramePre;
		hook.UserData = this;
		hook.Callback = [](ImGuiContext*, ImGuiContextHook* self) { static_cast<StartScreen*>(self->UserData)->m_Appearance.ApplyStyle(); };
		m_Hook = ImGui::AddContextHook(ImGui::GetCurrentContext(), &hook);

		m_List.Load();
		if (!m_List.Get().empty()) m_Selected = m_List.Get().front().File;
		m_Templates = ListTemplates({ Paths::Resolve("resources/editor/templates"), NamedFiles::GetUserFolder("templates") });
	}

	void StartScreen::OnDestroy()
	{
		ImGui::RemoveContextHook(ImGui::GetCurrentContext(), m_Hook);
	}

	void StartScreen::OnEvent(VizEngine::Event& event)
	{
		if (event.GetEventType() == VizEngine::EventType::FileDrop)
			Add(static_cast<VizEngine::FileDropEvent&>(event).GetPaths());
	}

	// ----- What the user can do -----

	void StartScreen::Open(const std::string& file)
	{
		if (Paths::ReadProjectName(Paths::Resolve(file)).empty())
		{
			m_List.Load();  // Then it is shown as missing
			m_Message = file + " is not there any more, or it is no project file.";
			m_IsMessageNew = true;
			return;
		}
		if (m_List.NeedsAnswer(file))  // Chapter 73e
		{
			m_Question = file;
			m_IsQuestionNew = true;
			return;
		}
		m_Next = file;
		Engine::Get().Quit();
	}

	void StartScreen::Add(const std::vector<std::string>& paths)
	{
		std::vector<std::string> files;
		std::string wrong;
		for (const std::string& path : paths)
		{
			const std::string file = FindProjectFile(Paths::Resolve(path));
			if (!file.empty() && !Paths::ReadProjectName(Paths::Resolve(file)).empty()) files.push_back(file);
			else wrong += "\n" + path;
		}
		m_List.Add(files);
		if (!files.empty()) m_Selected = files.front();
		if (wrong.empty()) return;
		m_Message = "There is no project in:" + wrong;
		m_IsMessageNew = true;
	}

	void StartScreen::TakeFound()
	{
		if (!m_Found.valid() || m_Found.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
		const std::vector<std::string> files = m_Found.get();
		const size_t before = m_List.Get().size();
		m_List.Add(files);
		m_Message = files.empty() ? "There is no project in this folder." : std::to_string(files.size()) + (files.size() == 1 ? " project found, " : " projects found, ")
			+ std::to_string(m_List.Get().size() - before) + " of them new.";
		m_IsMessageNew = true;
	}

	// ----- The window -----

	void StartScreen::OnImGuiRender()
	{
		m_Appearance.Update();
		TakeFound();
		m_Tools.Update();

		const ImGuiViewport* window = ImGui::GetMainViewport();
		ImGui::SetNextWindowPos(window->WorkPos);
		ImGui::SetNextWindowSize(window->WorkSize);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(2.0f, 1.5f) * ImGui::GetFontSize());
		ImGui::Begin("Projects", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus);
		ImGui::PopStyleVar();
		DrawTop();
		DrawTools();
		DrawProjects();
		DrawBottom();
		if (const auto then = std::exchange(m_Then, {})) then();
		DrawNewProject();
		if (!m_IsNew && m_Purpose != Purpose::Place && m_Dialog.Draw(m_Appearance.GetTheme()))
		{
			if (m_Purpose == Purpose::Project) Add(m_Dialog.GetPaths());
			else m_Found = std::async(std::launch::async, [this, folder = Paths::Resolve(m_Dialog.GetPaths().front())] { return SearchProjects(folder, m_IsStopped); });
		}
		DrawMessage();
		DrawVersionQuestion();
		m_About.Draw();
		ImGui::End();

		const bool isBusy = !ImGui::GetCurrentContext()->InputEventsTrail.empty() || ImGui::IsAnyMouseDown() || m_Dialog.IsReading() || m_Found.valid() || m_Tools.IsWorking();
		m_Idle.Update(ImGui::GetTime(), isBusy, true);
		Engine::Get().SetIdleWait(m_Idle.GetWait());
	}

	void StartScreen::DrawTop()
	{
		const float letter = ImGui::GetFontSize();
		ImGui::PushFont(nullptr, 1.8f * ImGui::GetStyle().FontSizeBase);
		ImGui::TextUnformatted("Projects");
		ImGui::PopFont();
		ImGui::SameLine();
		ImGui::TextDisabled("VizPsyche " VP_ENGINE_VERSION);

		ImGui::Spacing();
		const auto press = [](const char* icon, const std::string& name, ImGuiKeyChord keys)
		{
			return ImGui::Button((std::string(icon) + "  " + name).c_str()) || ImGui::Shortcut(keys);
		};
		const ImVec4 accent = ImGui::GetStyleColorVec4(ImGuiCol_CheckMark);
		ImGui::PushStyleColor(ImGuiCol_Text, accent);
		const bool wantsNew = press(Icons::Add, "New Project...", ImGuiMod_Ctrl | ImGuiKey_N);
		ImGui::PopStyleColor();
		ImGui::SetItemTooltip("Ctrl+N");
		ImGui::SameLine();
		const bool wantsAdd = press(Icons::FolderOpen, "Add a Project...", ImGuiMod_Ctrl | ImGuiKey_O);
		ImGui::SetItemTooltip("One that is on this computer already (Ctrl+O). You can also drop it on this window");
		ImGui::SameLine();
		ImGui::BeginDisabled(m_Found.valid());
		const bool wantsSearch = ImGui::Button((std::string(Icons::Search) + (m_Found.valid() ? "  Searching..." : "  Search a Folder...")).c_str());
		ImGui::EndDisabled();
		ImGui::SetItemTooltip("Adds all projects in it");
		if (wantsNew)
		{
			m_IsNew = true;
			if (m_Name.empty()) m_Name = "New Game";
			m_Place = m_List.Options.Folder;
			const std::vector<FolderPlace> places = ListPlaces();
			if (m_Place.empty() && !places.empty()) m_Place = places.front().Path + "/VizPsyche Projects";
			ImGui::OpenPopup(s_NewTitle);
		}
		if (wantsAdd)
		{
			m_Purpose = Purpose::Project;
			m_Dialog.Open("Add a Project", "Add", { { "Projects (*.vizproject)", [](const std::string& name) { return name.ends_with(".vizproject"); } } });
		}
		if (wantsSearch)
		{
			m_Purpose = Purpose::Search;
			m_Dialog.OpenForFolder("Search a Folder", "Search Here", "");
		}

		ImGui::SameLine(std::max(ImGui::GetCursorPosX(), ImGui::GetWindowWidth() - 31.0f * letter));
		ImGui::SetNextItemWidth(9.0f * letter);
		if (ImGui::Combo("##Order", &m_List.Options.Order, "Last opened\0Name\0Folder\0")) m_List.Save();
		ImGui::SetItemTooltip("Order. Projects with a star always come first");
		ImGui::SameLine();
		ImGui::SetNextItemWidth(-FLT_MIN);
		if (ImGui::InputTextWithHint("##Search", "Search", m_Search.InputBuf, IM_ARRAYSIZE(m_Search.InputBuf), ImGuiInputTextFlags_EscapeClearsAll)) m_Search.Build();
	}

	void StartScreen::DrawProjects()
	{
		ImGui::Spacing();
		if (ImGui::BeginChild("List", ImVec2(0.0f, -1.5f * ImGui::GetFrameHeightWithSpacing()), ImGuiChildFlags_Borders | ImGuiChildFlags_NavFlattened))
		{
			bool isEmpty = true;
			for (const KnownProject& project : m_List.Get())
			{
				if (!m_Search.PassFilter((project.Name + " " + project.File).c_str())) continue;
				isEmpty = false;
				DrawProject(project);
			}
			if (isEmpty) ImGui::TextDisabled(m_List.Get().empty() ? "No projects yet. Make a new one, or add one that you have." : "No project with this name");
		}
		ImGui::EndChild();
	}

	void StartScreen::DrawProject(const KnownProject& project)
	{
		const float letter = ImGui::GetFontSize(), height = 3.6f * letter;
		const ImVec2 corner = ImGui::GetCursorPos();
		ImGui::PushID(project.File.c_str());

		ImGui::SetNextItemAllowOverlap();  // The star is on top of it
		if (ImGui::Selectable("##Project", project.File == m_Selected, ImGuiSelectableFlags_AllowDoubleClick, ImVec2(0.0f, height))) m_Selected = project.File;
		const bool isPressed = ImGui::IsItemFocused() && ImGui::IsKeyPressed(ImGuiKey_Enter, false);
		if (isPressed || (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)))
			m_Then = [this, file = project.File] { Open(file); };
		if (ImGui::IsItemFocused() && ImGui::IsKeyPressed(ImGuiKey_Delete, false)) m_Then = [this, file = project.File] { m_List.Remove(file); };
		if (ImGui::BeginPopupContextItem())
		{
			m_Selected = project.File;
			DrawMenu(project);
			ImGui::EndPopup();
		}
		const ImVec2 end = ImGui::GetCursorPos();

		ImGui::SetCursorPos(corner + ImVec2(0.3f * letter, 0.5f * (height - ImGui::GetFrameHeight())));
		ImGui::PushStyleColor(ImGuiCol_Button, 0);
		ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(project.IsStarred ? ImGuiCol_CheckMark : ImGuiCol_TextDisabled));
		if (ImGui::Button(Icons::Star)) m_Then = [this, file = project.File] { m_List.SwitchStar(file); };
		ImGui::PopStyleColor(2);
		ImGui::SetItemTooltip(project.IsStarred ? "No star" : "Keep it at the top");

		// Files change only while the editor is open, and that is another start of the program
		auto& picture = m_Pictures.try_emplace(project.File).first->second;
		if (ImGui::IsWindowAppearing() && !picture)
		{
			VizEngine::Image image = ReadPicture(GetProjectPicture(project.File));
			image.Flip();
			if (!image.IsEmpty()) picture = std::make_shared<VizEngine::Texture>(image.Pixels.data(), image.Width, image.Height);
		}
		ImGui::SetCursorPos(corner + ImVec2(2.8f * letter, 0.2f * letter));
		DrawAsset(picture.get(), AssetKind::Scene, height - 0.4f * letter);

		const float left = 2.8f * letter + height + 0.4f * letter;
		ImGui::SetCursorPos(corner + ImVec2(left, 0.45f * letter));
		ImGui::PushFont(nullptr, 1.15f * ImGui::GetStyle().FontSizeBase);
		ImGui::TextUnformatted(project.Name.empty() ? "?" : project.Name.c_str());
		ImGui::PopFont();
		ImGui::SetCursorPos(corner + ImVec2(left, 2.0f * letter));
		if (project.IsMissing)
		{
			ImGui::TextColored(ToColor(m_Appearance.GetTheme().Warning), "%s  Not there any more:", Icons::Warning);
			ImGui::SameLine();
		}
		ImGui::TextDisabled("%s", project.File.c_str());

		const std::string time = project.Opened.empty() ? "Never opened" : project.Opened;
		ImGui::SameLine(ImGui::GetWindowWidth() - ImGui::CalcTextSize(time.c_str()).x - 1.5f * letter);
		ImGui::TextDisabled("%s", time.c_str());
		ImGui::SetCursorPos(end);
		ImGui::Dummy(ImVec2());  // ImGui wants an item after the cursor was moved
		ImGui::SetCursorPos(end);
		ImGui::PopID();
	}

	void StartScreen::DrawMenu(const KnownProject& project)
	{
		const std::string file = project.File;
		if (ImGui::MenuItem("Open", "Enter", false, !project.IsMissing)) m_Then = [this, file] { Open(file); };
		if (ImGui::MenuItem("Show in the File Manager", nullptr, false, !project.IsMissing))
			ImGui::GetPlatformIO().Platform_OpenInShellFn(ImGui::GetCurrentContext(), file.substr(0, file.rfind('/')).c_str());
		if (ImGui::MenuItem("Copy the Path")) ImGui::SetClipboardText(file.c_str());
		ImGui::Separator();
		if (ImGui::MenuItem("Remove from the List", "Del")) m_Then = [this, file] { m_List.Remove(file); };
		ImGui::SetItemTooltip("The files stay where they are");
	}

	void StartScreen::DrawBottom()
	{
		const float end = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;  // Of the line (Chapter 73e)
		const auto selected = std::find_if(m_List.Get().begin(), m_List.Get().end(), [this](const KnownProject& project) { return project.File == m_Selected; });
		ImGui::Spacing();
		ImGui::BeginDisabled(selected == m_List.Get().end() || selected->IsMissing);
		if (ImGui::Button("Open")) m_Then = [this] { Open(m_Selected); };
		ImGui::EndDisabled();
		ImGui::SameLine();
		const bool hasMissing = std::any_of(m_List.Get().begin(), m_List.Get().end(), [](const KnownProject& project) { return project.IsMissing; });
		ImGui::BeginDisabled(!hasMissing);
		if (ImGui::Button("Remove Missing")) m_Then = [this] { m_List.RemoveMissing(); };
		ImGui::EndDisabled();
		ImGui::SetItemTooltip("From the list. The files are gone already");
		ImGui::SameLine();
		if (ImGui::Checkbox("Open the last project at the start", &m_List.Options.OpenLast)) m_List.Save();
		ImGui::SetItemTooltip("Then \"Projects...\" in the menu \"File\" leads back to this list");

		// Chapter 73e
		const float about = ImGui::CalcTextSize("About").x + 2.0f * ImGui::GetStyle().FramePadding.x;
		const ToolReport& tools = m_Tools.Get();
		const std::string text = tools.State == ToolState::Checking ? "Looking for CMake and a compiler..." : tools.State == ToolState::Ready ? tools.Text : "";
		const float right = end - about;
		ImGui::SameLine(std::max(ImGui::GetCursorPosX(), right - ImGui::CalcTextSize(text.c_str()).x - ImGui::GetFontSize()));
		ImGui::TextDisabled("%s", text.c_str());
		ImGui::SetItemTooltip("Builds the code of your games");
		ImGui::SameLine(right);
		if (ImGui::Button("About")) m_About.Open();
	}

	// ----- Programs that are missing (Chapter 73e) -----

	void StartScreen::DrawTools()
	{
		const ToolReport& tools = m_Tools.Get();
		if (tools.State == ToolState::None || tools.State == ToolState::Checking || tools.State == ToolState::Ready) return;

		ImGui::Spacing();
		ImGui::BeginChild("Tools", ImVec2(), ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_NavFlattened);
		ImGui::PushTextWrapPos(0.0f);
		ImGui::TextColored(ToColor(m_Appearance.GetTheme().Warning), "%s  %s.", Icons::Warning, tools.Text.c_str());
#ifdef _WIN32
		ImGui::TextUnformatted("You can open projects, but not build their code. Visual Studio 2022 has everything, in version 17.14 or newer, with the part \"Desktop development with C++\".");
		const std::string help = "https://visualstudio.microsoft.com/downloads/";
		if (ImGui::Button("Open the Page of Visual Studio")) ImGui::GetPlatformIO().Platform_OpenInShellFn(ImGui::GetCurrentContext(), help.c_str());
		ImGui::SameLine();
#else
		static const std::string s_Command = []
		{
			std::ifstream stream("/etc/os-release");
			return GetInstallCommand(std::string(std::istreambuf_iterator<char>(stream), {}));
		}();
		ImGui::TextUnformatted("You can open projects, but not build their code.");
		if (!s_Command.empty())
		{
			ImGui::Text("This command installs what is needed:  %s", s_Command.c_str());
			if (ImGui::Button("Copy the Command")) ImGui::SetClipboardText(s_Command.c_str());
			ImGui::SameLine();
		}
#endif
		if (ImGui::Button("Check Again")) m_Then = [this] { m_Tools.Start(m_BuildOptions); };
		if (!tools.Output.empty())
		{
			ImGui::SameLine();
			if (ImGui::Button("Copy the Details")) ImGui::SetClipboardText(tools.Output.c_str());
			ImGui::SetItemTooltip("What CMake has written");
		}
		ImGui::PopTextWrapPos();
		ImGui::EndChild();
	}

	// ----- A project for another version (Chapter 73e) -----

	void StartScreen::DrawVersionQuestion()
	{
		if (m_Question.empty()) return;
		if (std::exchange(m_IsQuestionNew, false)) ImGui::OpenPopup(s_VersionTitle);
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetWorkCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		if (!ImGui::BeginPopupModal(s_VersionTitle, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings)) return;

		const std::filesystem::path file = Paths::Resolve(m_Question);
		if (ImGui::IsWindowAppearing()) m_Version = ReadProjectVersion(file);
		const bool isNewer = CompareVersions(m_Version, GetEngineVersion()) == VersionFit::Newer;
		ImGui::PushTextWrapPos(36.0f * ImGui::GetFontSize());
		ImGui::TextUnformatted((Paths::ReadProjectName(file) + " was made for " + (m_Version.empty() ? "an older version" : "version " + m_Version)
			+ " of VizPsyche. This is version " + GetEngineVersion() + ".").c_str());
		ImGui::Spacing();
		ImGui::TextUnformatted(isNewer ? "It can contain values that this version does not know, and saving may lose them. Make a copy of the project first."
			: "The update writes the new version into the project. Make a copy of the project first if you still need it in the older one.");
		ImGui::PopTextWrapPos();
		ImGui::Spacing();

		const bool isAccepted = ImGui::Button(isNewer ? "Open Anyway" : "Update and Open");
		ImGui::SetItemDefaultFocus();
		ImGui::SameLine();
		const bool isCancelled = ImGui::Button("Cancel") || (!ImGui::IsWindowAppearing() && ImGui::IsKeyPressed(ImGuiKey_Escape, false));
		if (isAccepted || isCancelled) ImGui::CloseCurrentPopup();
		ImGui::EndPopup();
		if (!isAccepted && !isCancelled) return;

		const std::string project = std::exchange(m_Question, {});
		if (isCancelled) return;
		if (isNewer) m_List.Accept(project, m_Version);
		else if (m_Message = UpdateProject(file); !m_Message.empty())
		{
			m_IsMessageNew = true;
			return;
		}
		Open(project);
	}

	// ----- A new project -----

	void StartScreen::DrawNewProject()
	{
		const float letter = ImGui::GetFontSize();
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetWorkCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		if (!ImGui::BeginPopupModal(s_NewTitle, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings)) return;

		auto& ui = Engine::Get().GetUIManager();
		if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
		ImGui::SetNextItemWidth(36.0f * letter);
		ui.InputText("Name", m_Name);
		ImGui::SetNextItemWidth(36.0f * letter);
		ui.InputText("Place", m_Place);
		ImGui::SameLine();
		if (ImGui::Button("Choose..."))
		{
			m_Purpose = Purpose::Place;
			m_Dialog.OpenForFolder("Where should it be?", "Take This Folder", m_Place);
		}
		if (m_Purpose == Purpose::Place && m_Dialog.Draw(m_Appearance.GetTheme())) m_Place = m_Dialog.GetPaths().front();

		ImGui::SeparatorText("Begin With");
		for (size_t i = 0; i < m_Templates.size(); i++)
		{
			ImGui::PushID(static_cast<int>(i));
			const ImVec2 corner = ImGui::GetCursorPos();
			if (ImGui::Selectable("##Template", i == m_Template, ImGuiSelectableFlags_NoAutoClosePopups, ImVec2(0.0f, 2.8f * letter))) m_Template = i;
			const ImVec2 end = ImGui::GetCursorPos();
			ImGui::SetCursorPos(corner + ImVec2(0.5f, 0.25f) * letter);
			ImGui::TextUnformatted(m_Templates[i].Name.c_str());
			ImGui::SetCursorPos(corner + ImVec2(0.5f, 1.5f) * letter);
			ImGui::TextDisabled("%s", m_Templates[i].Description.c_str());
			ImGui::SetCursorPos(end);
			ImGui::PopID();
		}

		// The line has a place even without a fault, so that the buttons do not move
		const std::string text = Paths::Clean(m_Place + "/" + m_Name);
		const fs::path folder = text.empty() || text.starts_with("assets") || text.starts_with("resources") ? fs::path() : Paths::Resolve(text);
		const std::string fault = m_Templates.empty() ? "The engine has no templates" : CheckNewProject(m_Name, folder);
		ImGui::Spacing();
		if (fault.empty()) ImGui::TextDisabled("%s", text.c_str());
		else ImGui::TextColored(ToColor(m_Appearance.GetTheme().Warning), "%s", fault.c_str());

		ImGui::BeginDisabled(!fault.empty());
		const bool isDone = ImGui::Button("Create and Open") || (fault.empty() && ImGui::IsWindowFocused() && ImGui::IsKeyPressed(ImGuiKey_Enter, false));
		ImGui::EndDisabled();
		ImGui::SameLine();
		const bool isCancelled = ImGui::Button("Cancel") || (ImGui::IsWindowFocused() && ImGui::IsKeyPressed(ImGuiKey_Escape, false));
		if (isDone || isCancelled)
		{
			m_IsNew = false;
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
		if (!isDone) return;

		m_List.Options.Folder = m_Place;
		m_Message = MakeProject(m_Templates[m_Template], m_Name, folder);
		m_IsMessageNew = true;
		if (!m_Message.empty()) return;
		m_List.Add({ FindProjectFile(folder) });
		Open(FindProjectFile(folder));
	}

	void StartScreen::DrawMessage()
	{
		if (m_Message.empty()) return;
		if (std::exchange(m_IsMessageNew, false)) ImGui::OpenPopup("Message");
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetWorkCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		if (!ImGui::BeginPopupModal("Message", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings)) return;
		ImGui::PushTextWrapPos(36.0f * ImGui::GetFontSize());
		ImGui::TextUnformatted(m_Message.c_str());
		ImGui::PopTextWrapPos();
		ImGui::Spacing();
		if (ImGui::Button("OK") || (!ImGui::IsWindowAppearing() && (ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_Escape, false))))
		{
			m_Message.clear();
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
	}
}
