// Editor/src/SceneFiles.cpp

#include "SceneFiles.h"
#include "Core/AssetList.h"
#include "Core/Trash.h"

#include <VizEngine/Core/Assets.h>
#include <VizEngine/Core/Paths.h>
#include <VizEngine/Core/SceneFile.h>
#include <VizEngine/Engine.h>

#include <algorithm>
#include <utility>

namespace Editor
{
	using VizEngine::Assets;
	using VizEngine::Engine;

	static VizEngine::SceneRuntime& GetRuntime() { return Engine::Get().GetSceneRuntime(); }

	SceneFiles::SceneFiles(Selection& selection) : m_Document(GetRuntime()), m_Selection(selection), m_History(GetRuntime())
	{
		m_Document.MarkSaved();  // A project without a first scene starts with an empty one
		m_History.Clear(m_Document.GetText());  // Chapter 70e
		m_HasRecovery = m_Recovery.Find();  // Chapter 67f
	}

	void SceneFiles::AddCommands(std::vector<Command>& commands)
	{
		commands.push_back({ "File", "New Scene", "Ctrl+N", [this] { WhenSaved([this] { New(); }); } });
		commands.push_back({ "File", "Open Scene...", "Ctrl+O", [this] { Show(Popup::Open); } });
		commands.push_back({ "File", "Save Scene", "Ctrl+S", [this] { m_Next = {}; Save(); } });
		commands.push_back({ "File", "Save Scene As...", "Ctrl+Shift+S", [this] { m_Next = {}; Show(Popup::SaveAs); } });

		// Chapter 70e
		Command undo{ "Edit", "Undo", "Ctrl+Z", [this] { GoTo(m_History.GetDone() - 1); }, {}, [this] { return m_History.GetDone() > 0; } };
		undo.Label = [this] { return m_History.GetDone() > 0 ? "Undo " + m_History.GetSteps()[m_History.GetDone() - 1].Name : "Undo"; };
		undo.Repeats = true;
		commands.push_back(std::move(undo));
		const auto canRedo = [this] { return m_History.GetDone() < m_History.GetSteps().size(); };
		Command redo{ "Edit", "Redo", "Ctrl+Y", [this] { GoTo(m_History.GetDone() + 1); }, {}, canRedo };
		redo.Label = [this, canRedo] { return canRedo() ? "Redo " + m_History.GetSteps()[m_History.GetDone()].Name : "Redo"; };
		redo.Repeats = true;
		commands.push_back(std::move(redo));
	}

	void SceneFiles::OnSceneLoaded()
	{
		m_Opening.clear();
		if (m_History.IsRestoring())
			m_Document.Compare();  // Saved is still what was saved (Chapter 70e)
		else if (m_IsUnsaved)
			m_Document.MarkUnsaved();
		else
		{
			m_ChangedPath.clear();
			m_Document.MarkSaved();
		}

		// Chapter 70e
		const std::string& path = m_Document.GetPath();
		if (m_History.IsRestoring() || m_IsSame)
			m_History.OnSceneRestored(m_Document.GetText(), m_Selection);
		else if (!path.empty() && path == m_History.GetPath())
			Look(true, "Loaded " + m_Document.GetName());  // Another program has changed the file, or the user wanted the old state
		else
			m_History.Clear(m_Document.GetText());
		m_HasAction = false;
		m_Looks = 1;
	}

	// ----- Play mode (Chapter 71f) -----

	BeforePlay SceneFiles::StartPlaying()
	{
		Look(m_HasAction);
		if (!m_HasRecovery)
			m_Recovery.Write(m_Document);  // The game can crash
		m_IsPlaying = true;
		return { m_Document.GetText(), m_Document.GetPath(), m_Document.GetMaterialText(), m_Selection };
	}

	void SceneFiles::EndPlaying()
	{
		m_IsPlaying = false;
		if (m_Document.IsSceneChanged())
			m_Document.Compare();  // Saved is still what was saved
		else
			m_Document.MarkSaved();  // A new build of the game can have new fields
		m_History.OnSceneRestored(m_Document.GetText(), m_Selection);
		m_HasAction = false;
		m_Looks = 1;
	}

	// ----- Undo (Chapter 70e) -----

	bool SceneFiles::Look(bool isAction, const std::string& name)
	{
		m_Document.Compare();
		return m_History.Look(m_Document.GetText(), m_Selection, isAction, name);
	}

	void SceneFiles::GoTo(size_t count)
	{
		if (m_History.IsRestoring() || m_IsPlaying) return;
		Look(false);
		m_History.GoTo(count);
	}

	void SceneFiles::LookForChanges(bool hasInput, bool isBusy)
	{
		if (hasInput)
		{
			// Some widgets change the scene one frame later
			m_HasAction = m_MayHaveChanged = true;
			m_Looks = 2;
		}
		const bool isLate = m_MayHaveChanged && ImGui::GetTime() >= m_NextCompare;
		if (isBusy || m_History.IsRestoring() || (m_Looks == 0 && !isLate)) return;

		if (Look(m_HasAction && m_Looks > 0))
			m_HasAction = false;  // What comes now belongs to that step
		if (m_Looks > 0)
		{
			m_Looks--;
			m_NextCompare = ImGui::GetTime() + 0.5;
		}
		else
			m_MayHaveChanged = false;
	}

	// ----- Other names (Chapter 72d) -----

	std::string SceneFiles::ChangeFiles(const NewNames& names, bool isMove)
	{
		if (m_IsPlaying || m_History.IsRestoring()) return "The scene is still loading";
		Look(std::exchange(m_HasAction, false));

		const FileChange change = PlanChange(names, isMove);
		std::string fault;
		if (!CarryOut(change, fault)) return fault;
		Follow(names, [&](const std::string& file)
		{
			// A model with other textures has to be loaded again. A scene with another material is still the same scene
			const auto isUser = [&](const FileChange::Text& text) { return text.User == file; };
			return !isMove && (names.contains(file) || (GetAssetKind(file) == AssetKind::Model && std::any_of(change.Texts.begin(), change.Texts.end(), isUser)));
		});
		return fault;
	}

	std::string SceneFiles::DeleteFiles(const std::vector<std::string>& paths, const NewNames& others)
	{
		if (m_IsPlaying || m_History.IsRestoring()) return "The scene is still loading";
		Look(std::exchange(m_HasAction, false));

		// First the files. If the trash does not take them, nobody has changed
		const FileChange change = PlanChange(others, false);
		if (!change.Fault.empty()) return change.Fault;
		std::vector<std::string> gone;
		std::string fault;
		for (const std::string& path : paths)
		{
			if (MoveToTrash(VizEngine::Paths::Resolve(path))) gone.push_back(path);
			else fault = path + " cannot be moved into the trash. It is still there.";
		}
		if (gone.empty()) return fault;
		if (fault.empty()) CarryOut(change, fault);
		Follow(others, [&](const std::string& file)
		{
			return std::any_of(gone.begin(), gone.end(), [&](const std::string& path) { return file == path || file.starts_with(path + "/"); });
		});
		return fault;
	}

	void SceneFiles::TakeContents(const std::vector<std::string>& paths)
	{
		if (m_IsPlaying || m_History.IsRestoring()) return;
		Look(std::exchange(m_HasAction, false));

		// Textures, materials and prefabs are watched (Chapter 57). Models with their textures and skies are not
		AssetFiles files;
		Follow({}, [&](const std::string& file)
		{
			const AssetKind kind = GetAssetKind(file);
			const auto isNew = [&](const std::string& path) { return std::find(paths.begin(), paths.end(), path) != paths.end(); };
			if (kind != AssetKind::Model) return kind == AssetKind::Sky && isNew(file);
			const std::vector<std::string>& uses = files.GetUses(file);
			return isNew(file) || std::any_of(uses.begin(), uses.end(), isNew);
		});
	}

	// The files are ready. Now what we have in memory
	void SceneFiles::Follow(const NewNames& names, const std::function<bool(const std::string& file)>& isOther)
	{
		const auto getNewID = [&](const std::string& id) { return isOther(GetFile(id)) ? "" : GetNewName(id, names); };
		const std::string path = m_Document.GetPath().empty() ? "" : getNewID(m_Document.GetPath());

		// Most files are not in the open scene. Then nothing has to be loaded again
		bool isConcerned = path != m_Document.GetPath() || ReplaceNames(m_Document.GetText(), names) != m_Document.GetText();
		for (const Assets::Entry& entry : Assets::GetList()) isConcerned |= getNewID(entry.ID) != entry.ID;
		if (!isConcerned) return;

		const std::string materials = ReplaceNames(m_Document.GetMaterialText(), names);
		Assets::Rename(getNewID);
		Assets::ReadChangedMaterials(materials);  // They are in memory again now, with the values that nobody has saved
		m_ChangedPath = GetNewName(m_ChangedPath, names);
		m_Document.Rename(names, path);
		m_History.Rename(names, path);  // Loads the scene before the next frame
	}

	// ----- What the commands do -----

	void SceneFiles::New()
	{
		// Through a text, like every scene that has no file. The runtime loads it before the next frame
		VizEngine::Scene scene;
		MakeNewScene(scene);
		GetRuntime().RestoreScene(VizEngine::WriteSceneText(scene), "");
	}

	void SceneFiles::Open(const std::string& path)
	{
		m_Opening = path;
		GetRuntime().SwitchScene(path);
	}

	void SceneFiles::Save()
	{
		const std::string path = GetRuntime().GetScenePath();
		if (path.empty())
			Show(Popup::SaveAs);
		else
			SaveTo(path);
	}

	void SceneFiles::SaveTo(const std::string& path)
	{
		// Not over the changes of somebody else. That question comes first (Chapter 67f)
		if (WaitsForAnswer() && path == m_ChangedPath)
		{
			m_Next = {};
			return;
		}
		if (m_Document.Save(path))
		{
			if (OnSaved)
				OnSaved(path);
			m_IsNextDue = true;  // Not at once. The next frame still needs this scene for its picture (Chapter 72c)
			return;
		}
		ShowMessage("Not everything could be written. The console says why.");
	}

	void SceneFiles::WhenSaved(std::function<void()> next)
	{
		m_Next = std::move(next);
		m_Document.Compare();  // The mark can be half a second old, and that would be too late here
		if (m_Document.IsChanged())
			Show(Popup::Question);
		else
			RunNext();
	}

	void SceneFiles::RunNext()
	{
		// First out of the member, because it can ask for the next popup
		if (const auto next = std::exchange(m_Next, {})) next();
	}

	bool SceneFiles::CanQuit()
	{
		if (WaitsForAnswer()) return false;
		if (!m_CanQuit)
		{
			WhenSaved([this]
			{
				m_CanQuit = true;
				if (!m_HasRecovery)
					m_Recovery.Clear();  // Not in OnDestroy(), which also runs after an exception (Chapter 67f)
				Engine::Get().Quit();
			});
		}
		return m_CanQuit;
	}

	// ----- What happens without a command (Chapter 67f) -----

	std::string SceneFiles::KeepScene()
	{
		Look(m_HasAction);  // The last one before the scene comes again (Chapter 70e)
		m_IsSame = true;
		const std::string& path = m_Document.GetPath();
		const bool isChanged = m_Document.IsSceneChanged();
		if (!m_HasRecovery)
			m_Recovery.Write(m_Document);  // The new code runs for the first time now
		if (!path.empty() && !isChanged)
		{
			m_Opening = path;
			return "";
		}

		m_IsUnsaved = isChanged;
		return m_Document.GetText();
	}

	void SceneFiles::CheckFile()
	{
		if (ImGui::GetTime() < m_NextFileCheck) return;
		m_NextFileCheck = ImGui::GetTime() + 0.25;
		if (!m_Document.HasFileChanged()) return;

		m_Document.Compare();
		if (m_Document.IsSceneChanged())
			m_ChangedPath = m_Document.GetPath();
		else
			Open(m_Document.GetPath());
	}

	// ----- The popups -----

	void SceneFiles::Show(Popup popup)
	{
		m_Popup = popup;
		m_IsNew = true;
		m_Search.Clear();
		if (popup == Popup::Open)
			m_Paths = ListScenes();
		if (popup == Popup::SaveAs)
		{
			const std::string path = GetRuntime().GetScenePath();
			m_Place.Open(path.empty() ? "assets/scenes" : path.substr(0, path.rfind('/')), path.empty() ? "" : m_Document.GetName(), ".scene");
		}
	}

	void SceneFiles::ShowMessage(const std::string& text)
	{
		m_Next = {};
		m_Message = text;
		Show(Popup::Message);
	}

	void SceneFiles::Draw(const Theme& theme, bool hasInput, bool isBusy)
	{
		// The runtime has tried it before this frame, and OnSceneLoaded() did not come
		if (!m_Opening.empty())
			ShowMessage(std::exchange(m_Opening, "") + " cannot be loaded. The console says why.");
		m_IsUnsaved = m_IsSame = false;
		if (std::exchange(m_IsNextDue, false))
			RunNext();
		if (const std::string wanted = std::exchange(m_Wanted, ""); !wanted.empty())  // Chapter 72
			WhenSaved([this, wanted] { Open(wanted); });

		// Questions that nobody has asked for wait until the user is done with the others (Chapter 67f)
		if (!m_IsPlaying)
			CheckFile();
		if (m_Popup == Popup::None && m_HasRecovery)
			Show(Popup::Recovery);
		else if (m_Popup == Popup::None && WaitsForAnswer())
			Show(Popup::FileChange);

		static const char* const titles[] = { "", "Open Scene", "Save Scene As", "Save the changes?", "Message", "Bring back your work?", "The file has changed" };
		const Popup popup = m_Popup;
		const char* title = titles[static_cast<int>(popup)];

		// Not where a command asks for it: its menu closes at once, and the popup would go with it (Chapter 67d)
		if (std::exchange(m_IsNew, false))
			ImGui::OpenPopup(title);
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetWorkCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		if (popup != Popup::None && ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings))
		{
			if (popup == Popup::Open) DrawOpen();
			if (popup == Popup::SaveAs) DrawSaveAs();
			if (popup == Popup::Question) DrawQuestion();
			if (popup == Popup::Message) DrawMessage();
			if (popup == Popup::Recovery) DrawRecovery();
			if (popup == Popup::FileChange) DrawFileChange();
			const bool needsAnswer = popup == Popup::Recovery || popup == Popup::FileChange;
			if (ImGui::IsKeyPressed(ImGuiKey_Escape, false) && !m_IsNew && !needsAnswer)
			{
				m_Popup = Popup::None;
				m_Next = {};
			}

			// Done, or another one is next. That one opens in the next frame
			if (m_Popup == Popup::None || m_IsNew)
				ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
		}

		if (!m_IsPlaying)
			LookForChanges(hasInput, isBusy);  // Chapter 70e
		if (!m_HasRecovery && !m_IsPlaying)
			m_Recovery.Update(ImGui::GetTime(), m_Document);
		DrawName(theme);
	}

	void SceneFiles::DrawOpen()
	{
		if (ImGui::IsWindowAppearing())
			ImGui::SetKeyboardFocusHere();
		const float width = 30.0f * ImGui::GetFontSize();
		ImGui::SetNextItemWidth(width);
		const bool isEntered = ImGui::InputTextWithHint("##Search", "Search", m_Search.InputBuf, IM_ARRAYSIZE(m_Search.InputBuf), ImGuiInputTextFlags_EnterReturnsTrue);
		m_Search.Build();

		std::string chosen;
		if (ImGui::BeginChild("Scenes", ImVec2(width, 15.0f * ImGui::GetTextLineHeightWithSpacing()), ImGuiChildFlags_Borders))
		{
			for (const std::string& path : m_Paths)
			{
				if (!m_Search.PassFilter(path.c_str())) continue;
				const bool isFirst = isEntered && chosen.empty();  // Enter takes the first one of the list
				if (ImGui::Selectable(path.c_str(), path == GetRuntime().GetScenePath()) || isFirst)
					chosen = path;
			}
		}
		ImGui::EndChild();
		if (!chosen.empty())
		{
			m_Popup = Popup::None;
			WhenSaved([this, chosen] { Open(chosen); });
		}
		if (ImGui::Button("Cancel"))
			m_Popup = Popup::None;
	}

	void SceneFiles::DrawSaveAs()
	{
		m_Place.Draw();  // Chapter 70b

		// Enter does not replace a file. That needs the mouse
		ImGui::BeginDisabled(!m_Place.IsValid());
		const bool isDone = ImGui::Button(m_Place.Exists() ? "Replace" : "Save")
			|| (m_Place.IsValid() && !m_Place.Exists() && ImGui::IsKeyPressed(ImGuiKey_Enter, false));
		ImGui::EndDisabled();
		ImGui::SameLine();
		const bool isCancelled = ImGui::Button("Cancel");
		if (isDone || isCancelled)
			m_Popup = Popup::None;
		if (isDone)
			SaveTo(m_Place.GetPath());
		else if (isCancelled)
			m_Next = {};
	}

	void SceneFiles::DrawQuestion()
	{
		ImGui::Text("\"%s\" has changes that are not saved.", m_Document.GetName().c_str());
		if (const auto& materials = m_Document.GetChangedMaterials(); !materials.empty())
		{
			ImGui::TextUnformatted("These files have materials with new values:");  // Chapter 70c
			for (const std::string& path : materials) ImGui::BulletText("%s", path.c_str());
		}
		ImGui::Spacing();

		// Each answer closes the popup. What follows can open another one
		if (ImGui::Button("Save"))
		{
			m_Popup = Popup::None;
			Save();
		}
		ImGui::SameLine();
		if (ImGui::Button("Don't Save"))
		{
			m_Popup = Popup::None;
			m_Document.RevertMaterials();  // They stay in memory when another scene opens
			RunNext();
		}
		ImGui::SameLine();
		if (ImGui::Button("Cancel"))
		{
			m_Popup = Popup::None;
			m_Next = {};
		}
	}

	void SceneFiles::DrawMessage()
	{
		ImGui::PushTextWrapPos(30.0f * ImGui::GetFontSize());
		ImGui::TextUnformatted(m_Message.c_str());
		ImGui::PopTextWrapPos();
		ImGui::Spacing();
		// The Enter that opened the message does not close it (Chapter 72d)
		if (ImGui::Button("OK") || (ImGui::IsKeyPressed(ImGuiKey_Enter, false) && !ImGui::IsWindowAppearing()))
			m_Popup = Popup::None;
	}

	// Chapter 67f
	void SceneFiles::DrawRecovery()
	{
		const std::string& path = m_Recovery.GetPath();
		const std::string name = path.empty() ? "A new scene" : path;
		ImGui::Text("The editor did not end normally. %s had changes that were not saved.", name.c_str());
		ImGui::Text("The copy of them was made %s.", m_Recovery.GetAge().c_str());
		if (m_Recovery.IsSceneNewer())
			ImGui::Text("The scene file is newer than that. If you restore the copy and save it, it replaces the file.");
		ImGui::Spacing();

		const bool isRestored = ImGui::Button("Restore");
		ImGui::SameLine();
		const bool isDiscarded = ImGui::Button("Discard");
		if (!isRestored && !isDiscarded) return;

		m_Popup = Popup::None;
		m_HasRecovery = false;
		if (isRestored)
		{
			m_IsUnsaved = true;
			m_Opening = name;
			VizEngine::Assets::ReadChangedMaterials(m_Recovery.GetMaterialText());  // Chapter 70c
			GetRuntime().RestoreScene(m_Recovery.GetText(), path);
		}
		else
			m_Recovery.Clear();
	}

	void SceneFiles::DrawFileChange()
	{
		ImGui::Text("Another program has changed %s, and you have changes that are not saved.", m_ChangedPath.c_str());
		ImGui::Text("With yours, the next Save replaces the file.");
		ImGui::Spacing();

		const bool isLoaded = ImGui::Button("Load the File");
		ImGui::SameLine();
		const bool isKept = ImGui::Button("Keep Mine");
		if (!isLoaded && !isKept) return;

		m_Popup = Popup::None;
		const std::string path = std::exchange(m_ChangedPath, "");
		if (isLoaded)
			Open(path);
		else
			m_Document.MarkUnsaved();  // Undoing the changes does not lead to the file any more
	}

	// ----- The name of the scene -----

	void SceneFiles::DrawName(const Theme& theme)
	{
		const std::string name = m_Document.GetName() + (m_IsPlaying ? " (playing)" : m_Document.IsChanged() ? "*" : "");
		const std::string title = name + " - " + VizEngine::Paths::GetProjectName() + " - VizPsyche Editor";
		if (title != m_Title)
			Engine::Get().SetTitle(title);
		m_Title = title;

		// Also in the menu bar, because a window without a frame has no title
		if (!ImGui::BeginMainMenuBar()) return;
		const std::set<std::string>& missing = m_Document.GetMissingPrefabs();  // Chapter 69d
		const std::string text = missing.empty() ? name
			: name + " (" + std::to_string(missing.size()) + (missing.size() == 1 ? " prefab" : " prefabs") + " missing)";
		const float place = ImGui::GetWindowWidth() - ImGui::CalcTextSize(text.c_str()).x - ImGui::GetFontSize();
		ImGui::SetCursorPosX(std::max(place, ImGui::GetCursorPosX()));  // Not over the menus of a narrow window
		const glm::vec3& color = missing.empty() ? theme.DimText : theme.Warning;
		ImGui::TextColored(ImVec4(color.x, color.y, color.z, 1.0f), "%s", text.c_str());
		if (!missing.empty() && ImGui::BeginItemTooltip())
		{
			for (const std::string& path : missing)
				ImGui::BulletText("%s", path.c_str());
			ImGui::TextUnformatted("The scene keeps everything until these files are back.");
			ImGui::EndTooltip();
		}
		ImGui::EndMainMenuBar();
	}
}
