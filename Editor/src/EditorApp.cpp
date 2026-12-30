// Editor/src/EditorApp.cpp

#include "EditorApp.h"
#include "Core/PictureFolder.h"
#include "Core/ProjectList.h"
#include "Core/Surfaces.h"
#include "Icons.h"
#include "StartScreen.h"

#include <VizEngine/Core/Input.h>
#include <VizEngine/Core/SceneRuntime.h>
#include <VizEngine/Engine.h>
#include <VizEngine/Events/ApplicationEvent.h>
#include <VizEngine/Log.h>
#include <VizEngine/Renderer/EntityShapes.h>
#include <VizEngine/Renderer/SceneRenderer.h>

#include <imgui.h>
#include <imgui_internal.h>  // DockBuilder
#include <spdlog/fmt/fmt.h>

#include <algorithm>
#include <utility>

namespace Editor
{
	using VizEngine::Engine;
	using VizEngine::Input;

	void EditorApp::OnCreate()
	{
		// Do both sides have the same ImGui?
		IMGUI_CHECKVERSION();

		// Only here. The Sandbox and the games keep their panels as they are
		// Arrow keys move through lists and trees (Chapter 69)
		ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_DockingEnable | ImGuiConfigFlags_NavEnableKeyboard;

		// The scene stays as it is in the file: no behaviour starts, no system of the game runs (Chapter 65)
		auto& runtime = Engine::Get().GetSceneRuntime();
		runtime.SetRunning(false);

		// Lights and cameras have no mesh (Chapter 61). The long name, because the game may have a system "Helpers"
		runtime.AddSystem("Editor: Helpers", VizEngine::Phase::LateUpdate, [this](VizEngine::Scene& scene, float)
		{
			m_Visibility.Update(scene);  // Chapter 71c
			m_Viewport.AddHelpers(scene, m_Visibility, m_Appearance.GetTheme());  // Chapter 71b
			m_Game.Update(scene);  // Chapter 71g
		}, VizEngine::RunWhenStopped);

		m_Viewport.Create(m_Entities.Options, [this](const std::string& fault) { m_SceneFiles.ShowMessage(fault); });
		m_Game.Create();  // Chapter 71g
		ConnectAssets();  // Chapter 72
		m_Appearance.LoadFonts();
		AddCommands();
		LoadPreferences();
		m_Code.Create([this]  // Chapter 72j
		{
			if (!m_Whole.empty()) return;
			m_Open.Console = true;
			ImGui::SetWindowFocus(ConsolePanel::Name);  // To the front of its tabs
		});

		// OnUpdate() is too late, because the frame of ImGui has begun by then (Chapter 67d)
		ImGuiContextHook hook;
		hook.Type = ImGuiContextHookType_NewFramePre;
		hook.UserData = this;
		hook.Callback = [](ImGuiContext*, ImGuiContextHook* self) { static_cast<EditorApp*>(self->UserData)->BetweenFrames(); };
		m_Hook = ImGui::AddContextHook(ImGui::GetCurrentContext(), &hook);
	}

	// Chapter 72
	void EditorApp::ConnectAssets()
	{
		m_Assets.Load();
		m_Assets.OpenScene = [this](const std::string& path) { m_SceneFiles.OpenWhenSaved(path); };
		m_Assets.AddToScene = [this](const std::vector<std::string>& ids) { m_Entities.Add(ids); };
		m_Hierarchy.AddAssets = [this](const std::vector<std::string>& ids, entt::entity parent, entt::entity before) { m_Entities.Add(ids, parent, before); };
		m_Viewport.OnDropped = [this](const EditResult& result) { m_Entities.Show(result); };
		m_SceneFiles.OnSaved = [this](const std::string& path) { m_Assets.Pictures.TakeScene(path, m_Viewport.GetCamera(1.0f)); };  // Chapter 72c
		// Chapter 72i
		const std::filesystem::path picture = GetProjectPicture(VizEngine::Paths::ToUtf8(VizEngine::Paths::GetProjectFile().generic_u8string()));
		m_Assets.Pictures.OnScenePicture = [picture](const VizEngine::Image& image) { WritePicture(picture, image); };
		if (std::error_code error; std::filesystem::exists(picture, error))
			m_PictureTime = 0.0;
		// Chapter 72f
		m_Import.Sources.Load();
		m_FileCommands.Import = [this](const std::string& folder) { m_Import.OpenDialog(folder); };
		m_FileCommands.ImportAgain = [this](const std::vector<std::string>& paths) { m_Import.ImportAgain(paths); };
		m_FileCommands.GetSource = [this](const std::string& path) { return m_Import.Sources.Get(path); };
		m_FileCommands.OnRenamed = [this](const NewNames& names)
		{
			m_Import.Sources.Rename(names);
			m_Inspector.Rename(names);  // Chapter 72g
		};
		// Chapter 72g
		m_Assets.ShowMaterials = [this](const std::vector<std::string>& ids) { m_Inspector.ShowMaterials(ids); };
		m_Inspector.SetPictures([this](const std::string& id) -> const VizEngine::Texture*
		{
			return Previews::CanShow(GetAssetKind(id)) ? m_Assets.Pictures.Get(id, ImGui::GetTime()) : nullptr;
		});
		// Chapter 73
		m_Project.SetPictures([this](const std::string& id) -> const VizEngine::Texture*
		{
			return Previews::CanShow(GetAssetKind(id)) ? m_Assets.Pictures.Get(id, ImGui::GetTime()) : nullptr;
		});
		m_Project.SetOpenCode([this](const std::string& file, int line)  // Chapter 73b
		{
			m_Code.Open(VizEngine::Paths::GetProjectFile().parent_path() / std::u8string(file.begin(), file.end()), line);
		});
		m_Project.OnRenamed = [this] { m_SceneFiles.OnProjectRenamed(); };
		m_FileCommands.SetStartScene = [this](const std::string& path) { m_Project.SetStartScene(path); };
		// Chapter 73c
		m_Export.SetPictures([this](const std::string& id) -> const VizEngine::Texture*
		{
			return Previews::CanShow(GetAssetKind(id)) ? m_Assets.Pictures.Get(id, ImGui::GetTime()) : nullptr;
		});
		m_Export.GetBuildOptions = [this] { return m_Code.GetOptions(); };
		m_Export.CountUnsaved = [this] { return m_SceneFiles.GetUnsaved().size(); };
		m_Export.Save = [this]
		{
			const auto command = std::find_if(m_Commands.begin(), m_Commands.end(), [](const Command& each) { return each.Name == "Save Scene"; });
			if (command->IsPossible()) command->Run();  // Not while the game plays
		};
		m_Export.ShowAsset = [this](const std::string& path) { ShowAsset(path); };
		m_Export.OnSettings = [this] { m_Project.TakeChange(); };
		m_Export.ShowPack = [this](const std::filesystem::path& file) { m_Pack.Open(file); };  // Chapter 73d
		// Chapter 72h
		m_Assets.CheckPrefabs = [this](const std::vector<entt::entity>& entities) { return m_Entities.CheckPrefabs(entities); };
		m_Assets.MakePrefabs = [this](const std::vector<entt::entity>& entities, const std::string& folder) { m_Entities.MakePrefabs(entities, folder); };
		m_Entities.ShowAsset = m_Inspector.ShowAsset = [this](const std::string& id) { ShowAsset(id); };
	}

	void EditorApp::ShowAsset(const std::string& id)
	{
		m_Open.Assets = true;
		m_Assets.Show(id);
	}

	// ----- Other projects (Chapter 72i) -----

	// There may be a question first, and the user can cancel. The next Quit() decides again what comes afterwards
	void EditorApp::Quit(std::optional<std::string> next)
	{
		m_Next = std::move(next);
		m_WantsQuit = true;
		Engine::Get().Quit();
	}

	// A new project has nothing to show in the list yet. Later, each saved scene gives a picture
	void EditorApp::TakeProjectPicture()
	{
		const std::string& path = Engine::Get().GetSceneRuntime().GetScenePath();
		if (m_PictureTime == 0.0 || ImGui::GetTime() < m_PictureTime || path.empty() || m_Play.IsActive()) return;
		m_PictureTime = 0.0;
		m_Assets.Pictures.TakeScene(path, m_Viewport.GetCamera(1.0f));
	}

	void EditorApp::BetweenFrames()
	{
		m_Layouts.ApplyNext(m_Open);
		m_Appearance.ApplyStyle();
		UpdateInput();  // Chapter 71g
	}

	void EditorApp::AddCommands()
	{
		// A command that switches something on and off
		const auto addSwitch = [this](const char* menu, const char* name, const char* keys, bool& value)
		{
			m_Commands.push_back({ menu, name, keys, [&value] { value = !value; }, [&value] { return value; } });
		};
		m_SceneFiles.AddCommands(m_Commands);
		m_Import.AddCommands(m_Commands);  // Chapter 72f
		// They belong to the scene as it was before the start (Chapter 71f)
		for (Command& command : m_Commands)
			command.IsPossible = [this, isPossible = command.IsPossible] { return !m_Play.IsActive() && (!isPossible || isPossible()); };
		m_Commands.push_back({ "File", "Preferences", "Ctrl+Comma", [this] { m_ShowPreferences = true; } });
		m_Project.AddCommands(m_Commands);  // Chapter 73
		m_Export.AddCommands(m_Commands);  // Chapter 73c
		m_Pack.AddCommands(m_Commands);  // Chapter 73d
		m_Commands.push_back({ "File", "Projects...", "Ctrl+Shift+Q", [this] { Quit(StartScreen::Argument); } });  // Chapter 72i
		m_Commands.push_back({ "File", "Quit", "Ctrl+Q", [this] { Quit({}); } });
		m_Entities.AddCommands(m_Commands);
		m_FileCommands.ShareCommands(m_Commands);  // Chapter 72d
		m_Project.ShareCommands(m_Commands);  // Chapter 73
		m_Hierarchy.DrawMenu = [this](bool isOnLine) { m_Entities.DrawMenu(m_Commands, isOnLine); };
		AddTools();  // Chapter 71d
		AddPlayCommands();  // Chapter 71f
		m_Code.AddCommands(m_Commands);  // Chapter 72j
		addSwitch("View", "Grid", "G", m_Viewport.Grid.Show);  // Chapter 71b
		addSwitch("View", "Icons", "", m_Viewport.Icons.Show);
		addSwitch("View", "All Shapes", "Ctrl+L", m_Viewport.Options.ShowShapes);
		addSwitch("View", "Overlay", "", m_Viewport.Options.ShowOverlay);
		m_Commands.push_back({ "View", "Focus the Selection", "F", [this]
		{
			const VizEngine::Scene& scene = Engine::Get().GetSceneRuntime().GetScene();
			m_Viewport.Focus(scene, m_Selection.GetEntities(scene));
		}, {}, [this] { return m_Selection.GetCount() > 0; } });  // Chapter 71
		m_Commands.push_back({ "View", "Go to the Camera of the Scene", "", [this]
		{
			m_Viewport.GoToSceneCamera(Engine::Get().GetSceneRuntime().GetScene());
		} });
		m_Commands.push_back({ "View", "Move the Camera of the Scene Here", "", [this]
		{
			const std::string fault = MoveSceneCamera(Engine::Get().GetSceneRuntime().GetScene(), m_Viewport.GetCameraPlace());
			if (!fault.empty())
				m_SceneFiles.ShowMessage(fault);
		} });
		addSwitch("Window", HierarchyPanel::Name, "", m_Open.Hierarchy);
		addSwitch("Window", InspectorPanel::Name, "", m_Open.Inspector);
		addSwitch("Window", ViewportPanel::Name, "", m_Open.Viewport);
		addSwitch("Window", GamePanel::Name, "", m_Open.Game);  // Chapter 71g
		addSwitch("Window", AssetPanel::Name, "", m_Open.Assets);  // Chapter 72
		addSwitch("Window", ConsolePanel::Name, "", m_Open.Console);
		addSwitch("Window", HistoryPanel::Name, "", m_Open.History);
		addSwitch("Window", StatisticsPanel::Name, "", m_Open.Statistics);  // Chapter 71c
		// Chapter 71g
		m_Commands.push_back({ "Window", "Whole Window", "F11", [this] { ToggleWhole(); }, [this] { return !m_Whole.empty(); }, [this] { return !m_Whole.empty() || m_Viewport.IsVisible() || m_Game.IsVisible(); } });
		m_Commands.back().WhileGameHasInput = true;
		m_Commands.push_back({ "Window", "Reset Layout", "", [this] { m_ResetLayout = true; } });
		m_About.AddCommands(m_Commands);  // Chapter 73e
	}

	// Chapter 71d
	void EditorApp::AddTools()
	{
		GizmoOptions& options = m_Viewport.Handles.Options;
		const auto addTool = [&](const char* name, const char* keys, const char* icon, int tool)
		{
			m_Commands.push_back({ "Tool", name, keys, [&options, tool] { options.Tool = tool; }, [&options, tool] { return options.Tool == tool; } });
			m_Commands.back().Icon = [icon] { return icon; };
		};
		addTool("Select", "Q", Icons::Select, GizmoOptions::Select);
		addTool("Move", "W", Icons::Move, GizmoOptions::Move);
		addTool("Turn", "E", Icons::Turn, GizmoOptions::Turn);
		addTool("Scale", "R", Icons::Scale, GizmoOptions::Scale);
		addTool("All at Once", "Y", Icons::Cubes, GizmoOptions::All);

		// Each time, the next one. The button says which one it is
		const auto addChoice = [&](const char* name, const char* keys, int& value, std::vector<std::pair<const char*, const char*>> choices)
		{
			Command command{ "Tool", name, keys, [&value, count = static_cast<int>(choices.size())] { value = (value + 1) % count; } };
			command.Label = [&value, name, choices] { return std::string(name) + ": " + choices[value].second; };
			command.Icon = [&value, choices] { return std::string(choices[value].first) + " " + choices[value].second; };
			m_Commands.push_back(std::move(command));
		};
		addChoice("Axes", "X", options.Axes, { { Icons::Globe, "World" }, { Icons::Cube, "Own" } });
		addChoice("Middle", "C", options.Middle, { { Icons::Common, "Common" }, { Icons::Component, "Each" }, { Icons::Circle, "Main" } });
		m_Commands.push_back({ "Tool", "Steps", "", [&options] { options.Steps = !options.Steps; }, [&options] { return options.Steps; } });
		m_Commands.back().Icon = [] { return Icons::Magnet; };

		// Chapter 71e
		m_Commands.push_back({ "Tool", "On Surfaces", "V", [&options] { options.Surfaces = !options.Surfaces; }, [&options] { return options.Surfaces; } });
		m_Commands.back().Icon = [] { return Icons::Surface; };
		m_Commands.push_back({ "Tool", "Drop", "End", [this] { DropSelection(); }, {}, [this] { return m_Selection.GetCount() > 0; } });
		m_Commands.back().Icon = [] { return Icons::Drop; };
	}

	// Chapter 71e
	void EditorApp::DropSelection()
	{
		VizEngine::Scene& scene = Engine::Get().GetSceneRuntime().GetScene();
		std::string names;
		for (const std::string& name : DropEntities(scene, m_Selection.GetOutermost(scene), m_Visibility.GetEntities(Mark::Hidden)))
			names += "\n" + name;
		if (!names.empty())
			m_SceneFiles.ShowMessage("There is nothing below:" + names);
	}

	// ----- Play mode (Chapter 71f) -----

	void EditorApp::AddPlayCommands()
	{
		const auto isEditing = [this] { return !m_Play.IsActive(); };
		const auto isRunning = [this] { return m_Play.CanStep(); };
		const auto add = [this](const char* name, const char* keys, const char* icon, std::function<void()> run, std::function<bool()> isPossible, std::function<bool()> isOn = {})
		{
			m_Commands.push_back({ "Game", name, keys, std::move(run), std::move(isOn), std::move(isPossible) });
			if (icon)
				m_Commands.back().Icon = [icon] { return icon; };
			m_Commands.back().WhileGameHasInput = true;  // Chapter 71g
		};
		add("Play", "F5", Icons::Play, [this] { Play(); }, isEditing);
		add("Play the First Scene", "Shift+F5", nullptr, [this] { Play(VizEngine::Paths::GetStartScene()); },
			[isEditing] { return isEditing() && !VizEngine::Paths::GetStartScene().empty(); });
		add("Hold", "F9", Icons::Hold, [this] { m_Play.Hold(m_Play.IsPlaying()); }, isRunning, [this] { return m_Play.GetState() == PlayState::Held; });
		add("One Step", "F10", Icons::Step, [this] { m_Play.Step(); }, isRunning);
		m_Commands.back().Repeats = true;
		add("Stop", "F8", Icons::Stop, [this] { m_Play.Stop(); }, [this] { return m_Play.IsActive(); });
		add("Keep Changes", "K", Icons::Keep, [this] { m_Play.Keep(m_Selection.GetEntities(Engine::Get().GetSceneRuntime().GetScene())); },
			[this] { return m_Play.IsActive() && m_Selection.GetCount() > 0; });
		m_Commands.back().WhileGameHasInput = false;  // K is a key of games
		m_Commands.back().Label = [this] { return m_Play.GetKeptCount() > 0 ? fmt::format("Keep Changes ({} kept)", m_Play.GetKeptCount()) : std::string("Keep Changes"); };
		add("Free the Mouse", "Shift+F1", nullptr, [this] { m_Game.ReleaseInput(); }, [this] { return m_Game.HasInput(); });  // Chapter 71g
	}

	// ----- The panel of the game (Chapter 71g) -----

	void EditorApp::ShowPanelsForGame()
	{
		m_IsPlayOver = false;
		if (!m_PanelsBefore)  // Otherwise a new build of the game starts it again
			m_PanelsBefore = { m_Open.Game, m_Viewport.IsVisible(), m_Whole };
		if (m_Game.Options.AtStart == GameViewOptions::Stay) return;
		m_Open.Game = true;
		m_Game.TakeInput();
		if (m_Game.Options.WholeAtStart || !m_Whole.empty())
			m_Whole = GamePanel::Name;
	}

	void EditorApp::ReturnFromGame()
	{
		if (!std::exchange(m_IsPlayOver, false) || !m_PanelsBefore) return;
		const PanelsBefore before = *std::exchange(m_PanelsBefore, std::nullopt);
		m_Whole = before.Whole;
		m_Open.Game = m_Open.Game && before.HasGame;
		if (before.ShowsViewport && !m_Viewport.IsVisible())
			ImGui::SetWindowFocus(ViewportPanel::Name);
	}

	// Before the frame of ImGui and the input of the game
	void EditorApp::UpdateInput()
	{
		const bool gameHasInput = m_Game.HasInput();
		Engine::Get().GetUIManager().SetGameArea(m_Game.GetArea());

		// Otherwise the arrow keys would also walk through the buttons of the panel, and Alt would open the menu
		ImGuiConfigFlags& flags = ImGui::GetIO().ConfigFlags;
		flags = gameHasInput || m_Project.TakesInput() ? flags & ~ImGuiConfigFlags_NavEnableKeyboard : flags | ImGuiConfigFlags_NavEnableKeyboard;
	}

	void EditorApp::ToggleWhole()
	{
		if (!m_Whole.empty())
			m_Whole.clear();
		else if (m_Game.HasInput() || !m_Viewport.IsVisible())
			m_Whole = GamePanel::Name;
		else
			m_Whole = ViewportPanel::Name;
		if (m_Game.HasInput())
			m_Game.TakeInput();  // Its new window needs the focus too
	}

	std::string EditorApp::GetKeys(const std::string& name) const
	{
		const auto command = std::find_if(m_Commands.begin(), m_Commands.end(), [&](const Command& each) { return each.Name == name; });
		return command != m_Commands.end() ? command->Keys : "";
	}

	void EditorApp::Play(const std::string& scene)
	{
		m_WantsQuit = false;  // An earlier wish, which the user has taken back
		if (m_Play.Options.ClearConsole)
			m_Console.Clear();
		VizEngine::Input::SetCursorCaptured(false);  // Nobody has asked for it yet (Chapter 71g)
		ShowPanelsForGame();
		m_Play.Start(m_SceneFiles.StartPlaying(), scene);
	}

	// The scene is as before the start
	void EditorApp::OnPlayEnd(VizEngine::Scene& scene)
	{
		m_Selection = m_Play.GetBefore().Selected;
		m_Selection.Update(scene);
		m_SceneFiles.EndPlaying();
		m_Game.ReleaseInput();  // Chapter 71g
		m_IsPlayOver = true;

		const size_t kept = m_Play.GetKeptCount();
		if (const std::vector<entt::entity> entities = m_Play.ApplyKept(); !entities.empty())
			m_SceneFiles.AddStep(entities.size() == 1 ? "Kept changes of " + GetName(scene, entities.front()) : fmt::format("Kept changes of {} entities", entities.size()));
		else if (kept > 0)
			m_SceneFiles.ShowMessage("Nothing was kept. The game has made these entities, so the scene does not have them.");

		if (std::exchange(m_WantsQuit, false))
			Engine::Get().Quit();
		else if (std::string first; m_Play.TakeRestart(first))
			Play(first);
	}

	bool EditorApp::OnGameFault(const std::string& fault)
	{
		if (!m_Play.IsActive()) return false;
		VP_ERROR("The game has thrown an exception. {}", fault);
		m_Play.OnFault();

		// It may have left windows open that it has begun. In OnImGuiRender(), they would be our own
		ImGuiContext& context = *ImGui::GetCurrentContext();
		if (!m_IsDrawing && context.WithinFrameScope)
		{
			const bool canAssert = std::exchange(context.IO.ConfigErrorRecoveryEnableAssert, false);
			ImGui::ErrorRecoveryTryToRecoverState(&context.StackSizesInNewFrame);
			context.IO.ConfigErrorRecoveryEnableAssert = canAssert;
		}
		return true;
	}

	bool EditorApp::CanQuit()
	{
		if (!m_Play.IsActive()) return m_SceneFiles.CanQuit();
		m_Play.Stop();  // If the user wants to quit, OnPlayEnd() goes on with it. Quit() in the game only ends the game
		return false;
	}

	glm::vec3 EditorApp::GetPlayColor() const
	{
		const Theme& theme = m_Appearance.GetTheme();
		return m_Play.GetState() == PlayState::Broken ? theme.Error : m_Play.GetState() == PlayState::Held ? theme.Warning : theme.Playing;
	}

	// In the middle of the menu bar
	void EditorApp::DrawPlayBar()
	{
		if (!ImGui::BeginMainMenuBar()) return;
		const float slider = 5.0f * ImGui::GetFontSize();
		ImGui::SetCursorPosX(std::max(0.5f * (ImGui::GetWindowWidth() - m_PlayBarWidth), ImGui::GetCursorPosX()));  // Not over the menus of a narrow window
		const float begin = ImGui::GetCursorPosX();
		DrawToolbar(m_Commands, "Game");
		ImGui::SetNextItemWidth(slider);
		ImGui::SliderFloat("##Speed", &m_Play.Speed, 0.1f, 4.0f, "%.2f x", ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp);
		if (ImGui::IsItemClicked(ImGuiMouseButton_Right))
			m_Play.Speed = 1.0f;
		ImGui::SetItemTooltip("Speed of the game. Right click: normal");
		ImGui::SameLine();
		m_PlayBarWidth = ImGui::GetCursorPosX() - begin;  // For the next frame
		ImGui::EndMainMenuBar();
	}

	// Chapter 67c
	void EditorApp::LoadPreferences()
	{
		m_Appearance.DescribeOptions(m_File);
		m_Preferences.AddPart("Appearance", "Appearance Theme Colors", [this] { m_Appearance.DrawTheme(); });
		m_Hierarchy.DescribeOptions(m_File);
		m_Entities.DescribeOptions(m_File);
		m_Inspector.DescribeOptions(m_File);
		m_Viewport.DescribeOptions(m_File);
		m_Game.DescribeOptions(m_File);  // Chapter 71g
		m_Rendering.Read({});  // The values before Load() are the defaults
		m_Rendering.Describe(m_File);
		m_Assets.DescribeOptions(m_File);  // Chapter 72
		m_FileCommands.DescribeOptions(m_File);  // Chapter 72d
		m_Import.DescribeOptions(m_File);  // Chapter 72e
		m_Console.DescribeOptions(m_File);
		m_Idle.DescribeOptions(m_File);
		m_Preferences.AddKeys(m_File, m_Commands);
		m_Layouts.DescribeOptions(m_File);
		m_SceneFiles.DescribeOptions(m_File);
		m_Play.DescribeOptions(m_File);  // Chapter 71f
		m_Code.DescribeOptions(m_File);  // Chapter 72j
		DescribePanels(m_File, m_Open);

		m_File.Load();
		m_Preferences.CheckKeys(m_File);
	}

	void EditorApp::OnDestroy()
	{
		ImGui::RemoveContextHook(ImGui::GetCurrentContext(), m_Hook);
		m_File.Save();
		m_Viewport.SavePlace();
	}

	void EditorApp::OnSceneLoaded(VizEngine::Scene& scene)
	{
		// Chapter 71f
		const bool isBack = m_Play.OnSceneLoaded();
		if (isBack || m_Play.IsActive())
		{
			m_Viewport.ForgetEntities();
			if (isBack) OnPlayEnd(scene);
			else m_Selection.Update(scene);  // The game has opened it. The rest still belongs to the scene from before the start
			m_Inspector.OnSceneLoaded();
			return;
		}

		if (!m_IsSameScene && !m_SceneFiles.GetHistory().IsRestoring())  // Chapter 70e
		{
			m_Viewport.OnSceneLoaded(scene, Engine::Get().GetSceneRuntime().GetScenePath());
			m_Visibility.Load(Engine::Get().GetSceneRuntime().GetScenePath());  // Chapter 71c
		}
		m_Viewport.ForgetEntities();  // Chapter 71
		m_SceneFiles.OnSceneLoaded();
		m_Selection.Update(scene);  // The entities are new, also if it is the same scene (Chapter 69)
		m_Inspector.OnSceneLoaded();
	}

	std::string EditorApp::KeepScene()
	{
		if (m_Play.IsActive()) return m_Play.KeepScene();  // Chapter 71f
		m_IsSameScene = true;  // A new scene has no path, so the viewport cannot know it
		return m_SceneFiles.KeepScene();
	}

	void EditorApp::OnUpdate(float)
	{
		m_IsSameScene = false;
		m_Selection.Update(Engine::Get().GetSceneRuntime().GetScene());
		// Chapter 71
		VizEngine::Scene& scene = Engine::Get().GetSceneRuntime().GetScene();
		m_HasPicked = m_Viewport.Update(scene, m_Selection, m_Appearance.GetTheme());
		if (m_HasPicked && m_Selection.GetMain() != entt::null)
			m_Hierarchy.ShowMain(scene, m_Selection);

		// Chapter 71g
		Input::OverruleCursor(m_Viewport.NeedsCursor() ? std::optional(true) : m_Game.HasInput() ? std::nullopt : std::optional(false));
	}

	void EditorApp::OnEvent(VizEngine::Event& event)
	{
		if (event.GetEventType() == VizEngine::EventType::WindowFocus)
			m_HasFocus = true;
		else if (event.GetEventType() == VizEngine::EventType::WindowLostFocus)
			m_HasFocus = false;
		else if (event.GetEventType() == VizEngine::EventType::WindowClose)
		{
			m_Next.reset();      // Chapter 72i
			m_WantsQuit = true;  // Chapter 71f
		}
		else if (event.GetEventType() == VizEngine::EventType::FileDrop)
			m_Import.OnDrop(static_cast<VizEngine::FileDropEvent&>(event).GetPaths());  // Chapter 72e
	}

	void EditorApp::OnImGuiRender()
	{
		// Chapter 71f
		m_IsDrawing = true;
		const bool wasStarting = m_Play.GetState() == PlayState::Starting;
		m_Play.EndFrame();
		if (wasStarting && !m_Play.IsPlaying())
			m_SceneFiles.ShowMessage("The first scene cannot be loaded. The console says why.");
		ReturnFromGame();  // Chapter 71g
		m_Entities.CanWriteFiles = m_Inspector.CanWriteFiles = m_Hierarchy.CanAddAssets = m_Viewport.CanAddAssets = !m_Play.IsActive();
		m_Viewport.FrameColor = m_Play.IsActive() && m_Play.Options.ShowFrame ? std::optional(GetPlayColor()) : std::nullopt;
		m_Game.FrameColor = m_Viewport.FrameColor;  // Chapter 71g

		m_Appearance.Update();
		if (m_Viewport.FrameColor)
		{
			const glm::vec3 color = glm::mix(m_Appearance.GetTheme().Background, *m_Viewport.FrameColor, 0.35f);
			ImGui::PushStyleColor(ImGuiCol_MenuBarBg, ImVec4(color.r, color.g, color.b, 1.0f));
		}
		DrawMenuBar(m_Commands);
		if (m_Viewport.FrameColor)
			ImGui::PopStyleColor();
		DrawPlayBar();
		m_Code.Update(m_Appearance.GetTheme());  // Chapter 72j
		m_Entities.Draw(m_Appearance.GetTheme());
		m_ResetLayout |= m_Layouts.DrawMenu(m_Open);
		// A key without Ctrl may be a command now, but not while it moves the camera (Chapter 67c).
		// ImGui would also run it behind a popup that waits for an answer (Chapter 67e)
		const bool gameHasInput = m_Game.HasInput();  // Chapter 71g
		if (!m_Preferences.IsWaitingForKey() && !m_Project.TakesInput() && (gameHasInput || !Input::IsCursorCaptured()) && !ImGui::GetTopMostPopupModal()
			&& !m_Viewport.Handles.GetDragged() && !ImGui::IsDragDropActive())  // Chapters 71d and 72
			RunShortcuts(m_Commands, gameHasInput);
		PlacePanels();
		if ((m_Whole == ViewportPanel::Name && !m_Open.Viewport) || (m_Whole == GamePanel::Name && !m_Open.Game))
			m_Whole.clear();  // Closed in the menu
		// Next to a panel that fills the window, all others are closed for a while (Chapter 71g)
		bool isClosed = false;
		const auto show = [&](const char* name, bool& isOpen) -> bool& { return m_Whole.empty() || m_Whole == name ? isOpen : isClosed; };
		const Theme& theme = m_Appearance.GetTheme();
		VizEngine::Scene& scene = Engine::Get().GetSceneRuntime().GetScene();
		m_Hierarchy.Draw(show(HierarchyPanel::Name, m_Open.Hierarchy), scene, m_Selection, m_Visibility, theme, m_SceneFiles.GetPartChanges());
		m_Inspector.Draw(show(InspectorPanel::Name, m_Open.Inspector), scene, m_Selection, theme, m_SceneFiles.GetPartChanges(), m_SceneFiles.GetChangedMaterials(), m_Entities.Options);
		m_Viewport.PreviewRatio = m_Game.GetScreen().GetRatio();
		m_Viewport.Draw(show(ViewportPanel::Name, m_Open.Viewport), m_Whole == ViewportPanel::Name, scene, m_Selection, m_Visibility, m_Commands, theme);
		m_Game.Draw(show(GamePanel::Name, m_Open.Game), m_Play.IsPlaying(), m_Whole == GamePanel::Name, GetKeys("Free the Mouse"), m_Viewport.Options);
		m_Assets.Draw(show(AssetPanel::Name, m_Open.Assets), !m_Play.IsActive(), theme);  // Chapter 72
		m_FileCommands.Draw(!m_Play.IsActive(), theme);  // Chapter 72d
		m_Import.Draw(!m_Play.IsActive(), theme);  // Chapter 72e
		m_Console.Draw(show(ConsolePanel::Name, m_Open.Console), m_Appearance);
		m_History.Draw(show(HistoryPanel::Name, m_Open.History), m_SceneFiles);
		m_Statistics.Draw(show(StatisticsPanel::Name, m_Open.Statistics), scene, m_Viewport.GetView(), m_Visibility, m_Selection.GetEntities(scene));  // Chapter 71c

		m_Rendering.Read(Engine::Get().GetSettings());
		m_Preferences.Draw(m_ShowPreferences, m_File, m_Appearance.GetTheme());
		ApplyRendering();
		m_Project.Draw(m_Appearance.GetTheme());  // Chapter 73
		m_Export.Draw(m_Appearance.GetTheme());  // Chapter 73c
		m_Pack.Draw(m_Appearance.GetTheme());  // Chapter 73d
		m_About.Draw();  // Chapter 73e

		// When a slider or a menu is let go, not in each frame in which it moves
		const bool isWidgetActive = ImGui::IsAnyItemActive();
		if (m_WasWidgetActive && !isWidgetActive)
			m_File.Save();
		m_WasWidgetActive = isWidgetActive;
		DrawSceneFiles(isWidgetActive);
		TakeProjectPicture();
		UpdateIdle();
		m_IsDrawing = false;
	}

	// Chapter 70
	void EditorApp::SelectEntity(entt::entity entity)
	{
		VizEngine::Scene& scene = Engine::Get().GetSceneRuntime().GetScene();
		m_Selection.Clear();
		m_Selection.Add(scene.GetID(entity));
		m_Selection.Update(scene);
		m_Hierarchy.ShowMain(scene, m_Selection);
	}

	// Chapter 67e
	void EditorApp::DrawSceneFiles(bool isWidgetActive)
	{
		// Only what can change a scene. Moving the mouse is no reason to look at all entities
		// The answer to a click in the viewport comes later than the click (Chapter 71)
		bool hasInput = m_HasPicked;
		for (const ImGuiInputEvent& event : ImGui::GetCurrentContext()->InputEventsTrail)
			hasInput |= event.Type == ImGuiInputEventType_MouseButton || event.Type == ImGuiInputEventType_Key;

		// Tab goes to the next text field at once. The value of the last one is there now, and is a step (Chapter 70e)
		const ImGuiID typed = ImGui::GetActiveID() == ImGui::GetCurrentContext()->InputTextState.ID ? ImGui::GetActiveID() : 0;
		const ImGuiID last = std::exchange(m_TypedField, typed);
		if (last && typed && typed != last)
			isWidgetActive = false;
		m_SceneFiles.Draw(m_Appearance.GetTheme(), hasInput, isWidgetActive || VizEngine::Input::IsCursorCaptured());
		if (m_Play.IsActive()) return;  // The game can open other scenes (Chapter 71f)
		m_Viewport.SetScenePath(Engine::Get().GetSceneRuntime().GetScenePath());  // Save As changes it
		m_Visibility.SetPath(Engine::Get().GetSceneRuntime().GetScenePath());
	}

	void EditorApp::ApplyRendering()
	{
		Engine& engine = Engine::Get();
		if (m_Rendering.Write(engine.GetGraphicsSettings()))
			engine.GetSceneRenderer().ApplyGraphics(engine.GetGraphicsSettings());
		if (m_Rendering.VSync != engine.GetSettings().Window.VSync)
			engine.SetVSync(m_Rendering.VSync);
	}

	void EditorApp::UpdateIdle()
	{
		// The trail has everything that ImGui got from mouse and keyboard for this frame
		const bool hasInput = !ImGui::GetCurrentContext()->InputEventsTrail.empty() || ImGui::IsAnyMouseDown() || m_Import.IsBusy();
		m_Assets.Pictures.Update(ImGui::GetTime(), hasInput || m_Viewport.IsMoving(), !m_Play.IsActive());  // Chapter 72b
		m_Idle.Update(ImGui::GetTime(), hasInput || m_Viewport.IsMoving() || m_Play.IsPlaying() || m_Assets.Pictures.IsWorking() || m_Code.IsWorking() || m_Export.IsWorking() || m_Pack.IsWorking() || m_Project.TakesInput(), m_HasFocus);
		Engine::Get().SetIdleWait(m_Idle.GetWait());
	}

	// If the layout is older than the panel, it gets a place next to the viewport (Chapter 69) or to another panel (Chapter 70e).
	// Without a side, it becomes a tab of its neighbor (Chapter 71c)
	static void PlaceNewPanel(ImGuiID space, const char* name, const char* neighbor, ImGuiDir side)
	{
		if (ImGui::FindWindowSettingsByID(ImHashStr(name))) return;
		const ImGuiWindowSettings* settings = ImGui::FindWindowSettingsByID(ImHashStr(neighbor));
		const ImGuiDockNode* node = settings ? ImGui::DockBuilderGetNode(settings->DockId) : nullptr;
		if (!node) return;
		ImGui::DockBuilderSetNodeSize(node->ID, node->SizeRef);  // The one in the file. It has no other before the first frame
		ImGuiID place = settings->DockId, rest = 0;
		if (side != ImGuiDir_None)
			ImGui::DockBuilderSplitNode(settings->DockId, side, 0.25f, &place, &rest);
		ImGui::DockBuilderDockWindow(name, place);
		ImGui::DockBuilderFinish(space);
	}

	// The whole window below the menu bar is a place for panels. ImGui keeps the user's own layout in a file
	void EditorApp::PlacePanels()
	{
		const ImGuiID space = ImHashStr("Editor");
		if (m_ResetLayout || !ImGui::DockBuilderGetNode(space))
		{
			if (m_ResetLayout)
			{
				m_Open = {};
				m_Layouts.Options.Current.clear();
			}
			m_ResetLayout = false;

			ImGui::DockBuilderRemoveNode(space);
			ImGui::DockBuilderAddNode(space, ImGuiDockNodeFlags_DockSpace);
			ImGui::DockBuilderSetNodeSize(space, ImGui::GetMainViewport()->WorkSize);
			ImGuiID bottom = 0, left = 0, right = 0, history = 0, rest = 0;
			ImGui::DockBuilderSplitNode(space, ImGuiDir_Right, 0.25f, &right, &rest);
			ImGui::DockBuilderSplitNode(rest, ImGuiDir_Down, 0.25f, &bottom, &rest);
			ImGui::DockBuilderSplitNode(rest, ImGuiDir_Left, 0.3f, &left, &rest);
			ImGui::DockBuilderSplitNode(bottom, ImGuiDir_Right, 0.25f, &history, &bottom);
			ImGui::DockBuilderDockWindow(HierarchyPanel::Name, left);
			ImGui::DockBuilderDockWindow(InspectorPanel::Name, right);
			ImGui::DockBuilderDockWindow(ViewportPanel::Name, rest);
			ImGui::DockBuilderDockWindow(GamePanel::Name, rest);  // Chapter 71g
			ImGui::DockBuilderDockWindow(AssetPanel::Name, bottom);  // Chapter 72
			ImGui::DockBuilderDockWindow(ConsolePanel::Name, bottom);
			ImGui::DockBuilderDockWindow(HistoryPanel::Name, history);
			ImGui::DockBuilderDockWindow(StatisticsPanel::Name, bottom);  // A tab next to the console (Chapter 71c)
			ImGui::DockBuilderFinish(space);
		}
		else
		{
			PlaceNewPanel(space, HierarchyPanel::Name, ViewportPanel::Name, ImGuiDir_Left);
			PlaceNewPanel(space, InspectorPanel::Name, ViewportPanel::Name, ImGuiDir_Right);
			PlaceNewPanel(space, HistoryPanel::Name, ConsolePanel::Name, ImGuiDir_Right);
			PlaceNewPanel(space, StatisticsPanel::Name, ConsolePanel::Name, ImGuiDir_None);
			PlaceNewPanel(space, GamePanel::Name, ViewportPanel::Name, ImGuiDir_None);  // Chapter 71g
			PlaceNewPanel(space, AssetPanel::Name, ConsolePanel::Name, ImGuiDir_None);  // Chapter 72
		}
		// Only kept alive while one panel fills the window: the others know their places, and nothing is drawn (Chapter 71g)
		ImGui::DockSpaceOverViewport(space, nullptr, m_Whole.empty() ? ImGuiDockNodeFlags_None
			: ImGuiDockNodeFlags_KeepAliveOnly | ImGuiDockNodeFlags_PassthruCentralNode);
	}
}
