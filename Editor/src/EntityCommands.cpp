// Editor/src/EntityCommands.cpp

#include "EntityCommands.h"
#include "Core/FileChanges.h"

#include "Core/HierarchyLines.h"
#include "Core/SceneDocument.h"

#include <VizEngine/Core/Components.h>
#include <VizEngine/Core/Prefab.h>
#include <VizEngine/Core/SceneFile.h>
#include <VizEngine/Core/SceneRuntime.h>
#include <VizEngine/Engine.h>
#include <VizEngine/Log.h>

#include <algorithm>
#include <utility>

namespace Editor
{
	static VizEngine::Scene& GetScene() { return VizEngine::Engine::Get().GetSceneRuntime().GetScene(); }

	EntityCommands::EntityCommands(Selection& selection, Visibility& visibility, HierarchyPanel& hierarchy, const ViewportPanel& viewport, History& history,
		std::function<void(const std::string&)> showFault)
		: m_Selection(selection), m_Visibility(visibility), m_Hierarchy(hierarchy), m_Viewport(viewport), m_History(history), m_ShowFault(std::move(showFault))
	{
	}

	void EntityCommands::AddCommands(std::vector<Command>& commands)
	{
		const auto isSelected = [this] { return m_Selection.GetMain() != entt::null; };
		const auto isOtherCamera = [this]
		{
			const entt::entity main = m_Selection.GetMain();
			return main != entt::null && main != GetScene().GetActiveCamera() && GetScene().GetRegistry().all_of<VizEngine::Transform, VizEngine::CameraLens>(main);
		};

		commands.push_back({ "Edit", "Cut", "Ctrl+X", [this] { Delete(true); }, {}, isSelected });
		commands.push_back({ "Edit", "Copy", "Ctrl+C", [this] { Copy(); }, {}, isSelected });
		commands.push_back({ "Edit", "Paste", "Ctrl+V", [this] { Paste(false); } });
		commands.push_back({ "Edit", "Paste Below", "Ctrl+Shift+V", [this] { Paste(true); }, {}, isSelected });
		commands.push_back({ "Edit", "Duplicate", "Ctrl+D", [this] { Show(DuplicateEntities(GetScene(), m_Selection.GetOutermost(GetScene()), Options)); }, {}, isSelected });
		commands.push_back({ "Edit", "Group", "Ctrl+G", [this] { Show(GroupEntities(GetScene(), m_Selection.GetOutermost(GetScene()), Options)); }, {}, isSelected });
		commands.push_back({ "Edit", "Rename", "F2", [this] { m_Hierarchy.StartRenaming(GetScene(), m_Selection.GetMain()); }, {}, isSelected });
		commands.push_back({ "Edit", "Delete", "Delete", [this] { Delete(false); }, {}, isSelected });
		commands.push_back({ "Edit", "Use as the Camera of the Scene", "", [this] { GetScene().SetActiveCamera(m_Selection.GetMain()); }, {}, isOtherCamera });

		static constexpr std::pair<const char*, NewEntity> kinds[] = {
			{ "Empty", NewEntity::Empty }, { "Cube", NewEntity::Cube }, { "Sphere", NewEntity::Sphere }, { "Plane", NewEntity::Plane },
			{ "Light", NewEntity::Light }, { "Sun", NewEntity::Sun }, { "Camera", NewEntity::Camera }, { "Sky", NewEntity::Sky } };
		for (const auto& [name, kind] : kinds)
			commands.push_back({ "Create", name, "", [this, kind = kind] { Create(kind); } });

		// Chapter 69c
		const auto isCopy = [this] { return GetOuterCopy() != entt::null && VizEngine::IsPrefabComplete(GetScene(), GetOuterCopy()); };
		const auto isPart = [this, isCopy] { return isCopy() && m_Selection.GetMain() != GetOuterCopy(); };
		commands.push_back({ "Prefab", "Save as Prefab...", "", [this] { SaveAsPrefab(); }, {}, [this, isSelected] { return CanWriteFiles && isSelected(); } });  // Chapter 70b
		commands.push_back({ "Prefab", "Revert Part", "", [this] { RevertParts(); }, {}, isPart });
		commands.push_back({ "Prefab", "Revert Whole Copy", "", [this] { VizEngine::RevertPrefab(GetScene(), GetOuterCopy()); }, {}, isCopy });
		commands.push_back({ "Prefab", "Unpack", "", [this] { VizEngine::UnpackPrefab(GetScene(), GetOuterCopy()); }, {}, isCopy });
		commands.push_back({ "Prefab", "Show in the Asset Browser", "", [this] { ShowAsset(VizEngine::GetPrefabPath(GetScene(), GetOuterCopy())); }, {}, isCopy });  // Chapter 72
		AddVisibilityCommands(commands);
	}

	// Chapter 71c
	std::vector<entt::entity> EntityCommands::GetMainFirst() const
	{
		std::vector<entt::entity> entities = m_Selection.GetEntities(GetScene());
		if (const auto main = std::find(entities.begin(), entities.end(), m_Selection.GetMain()); main != entities.end())
			std::iter_swap(main, entities.begin());
		return entities;
	}

	void EntityCommands::AddVisibilityCommands(std::vector<Command>& commands)
	{
		const auto isSelected = [this] { return m_Selection.GetMain() != entt::null; };
		const auto addMark = [&](Mark mark, const char* name, const char* opposite, const char* keys)
		{
			Command command{ "Visibility", name, keys, [this, mark] { m_Visibility.Switch(mark, GetScene(), GetMainFirst()); }, {}, isSelected };
			command.Label = [this, mark, name, opposite]
			{
				return IsMarked(m_Visibility.GetState(mark, m_Selection.GetMain())) ? opposite : name;
			};
			commands.push_back(std::move(command));
		};
		addMark(Mark::Hidden, "Hide", "Show", "H");
		commands.push_back({ "Visibility", "Only the Selection", "Shift+H", [this]
		{
			if (m_Visibility.IsIsolated())
				m_Visibility.StopIsolating();
			else
				m_Visibility.Isolate(GetScene(), m_Selection.GetEntities(GetScene()));
		}, [this] { return m_Visibility.IsIsolated(); }, [this, isSelected] { return m_Visibility.IsIsolated() || isSelected(); } });
		commands.push_back({ "Visibility", "Show Everything", "Alt+H", [this] { m_Visibility.Clear(Mark::Hidden); }, {}, [this] { return m_Visibility.HasAny(Mark::Hidden); } });
		addMark(Mark::Locked, "Lock", "Unlock", "L");
		commands.push_back({ "Visibility", "Unlock Everything", "Alt+L", [this] { m_Visibility.Clear(Mark::Locked); }, {}, [this] { return m_Visibility.HasAny(Mark::Locked); } });

		// The only one of them that changes the scene. The eye in the tree did it from Chapter 69 on
		Command off{ "Visibility", "Switch Off in the Game", "Alt+Shift+A", [this]
		{
			const bool isOn = GetScene().IsEnabled(m_Selection.GetMain());
			for (entt::entity entity : m_Selection.GetEntities(GetScene()))
				GetScene().SetEnabled(entity, !isOn);
		}, {}, isSelected };
		off.Label = [this, isSelected] { return isSelected() && !GetScene().IsEnabled(m_Selection.GetMain()) ? "Switch On in the Game" : "Switch Off in the Game"; };
		commands.push_back(std::move(off));
	}

	void EntityCommands::DescribeOptions(VizEngine::FieldFile& file)
	{
		file.AddGroup("Editing", Options)
			.Field("Ask Before Deleting", &EditingOptions::AskBeforeDelete)
			.Field("Ask Before Applying", &EditingOptions::AskBeforeApply).Help("Before one value of a copy is written into its prefab file")
			.Field("Number Copies", &EditingOptions::NumberCopies).Help("Duck, Duck 2, Duck 3. Otherwise, a copy has the same name")
			.Field("Create in View", &EditingOptions::CreateInView).Help("New entities are in front of the camera. Otherwise, they are at the origin")
			.Field("Distance", &EditingOptions::Distance, { 0.5f, 100.0f }).Help("Meters from the camera to a new entity")
			.Field("Step", &EditingOptions::Step, { 0.0f, 10.0f }).Help("The place of a new entity is a multiple of this. 0: not rounded");
	}

	// ----- What the commands do -----

	void EntityCommands::Create(NewEntity kind)
	{
		Show(CreateEntity(GetScene(), kind, m_IsBelow ? m_Selection.GetMain() : entt::null, GetNewPlace(m_Viewport.GetCameraPlace(), Options), Options));
	}

	void EntityCommands::Copy()
	{
		VizEngine::Scene& scene = GetScene();
		const std::vector<entt::entity> entities = m_Selection.GetOutermost(scene);
		if (const std::string fault = CheckCopy(scene, entities); !fault.empty())
			m_ShowFault(fault);
		else
			ImGui::SetClipboardText(VizEngine::WriteBranches(scene, entities).c_str());
	}

	void EntityCommands::Paste(bool isBelow)
	{
		VizEngine::Scene& scene = GetScene();
		const entt::entity main = m_Selection.GetMain();
		entt::entity parent = main, before = entt::null;
		if (!isBelow && main != entt::null)
		{
			parent = scene.GetParent(main);
			before = GetPlaceAfter(scene, main);
		}
		const char* text = ImGui::GetClipboardText();  // nullptr if it contains no text
		Show(PasteEntities(scene, text ? text : "", parent, before, m_Hierarchy.Options.KeepPlace, Options));
	}

	void EntityCommands::Delete(bool isCut)
	{
		VizEngine::Scene& scene = GetScene();
		const std::vector<entt::entity> entities = m_Selection.GetOutermost(scene);
		const Loss loss = CountLoss(scene, entities);
		const std::string fault = isCut ? CheckCopy(scene, entities) : "";
		if (!fault.empty())
		{
			m_ShowFault(fault);
			return;
		}

		// The clipboard keeps the entities, but not what points to them
		m_IsCut = isCut;
		if (Options.AskBeforeDelete && (!isCut || loss.References > 0 || loss.HasActiveCamera))
			m_IsQuestionNew = true;
		else
			DeleteNow();
	}

	void EntityCommands::DeleteNow()
	{
		if (m_IsCut)
			Copy();
		const std::vector<entt::entity> entities = m_Selection.GetOutermost(GetScene());
		if (const Loss loss = CountLoss(GetScene(), entities); !Options.AskBeforeDelete && (loss.References > 0 || loss.HasActiveCamera))
			VP_WARN("Deleted {} entities. References of others that are empty now: {}{}", loss.Entities, loss.References,
				loss.HasActiveCamera ? ". The scene has no camera any more" : "");  // Chapter 70e
		entt::entity next = entt::null;
		VizEngine::Engine::Get().RunGame([&] { next = DeleteEntities(GetScene(), entities); });  // Chapter 71f

		// Nothing that the user cannot see, because the next Delete would hit it
		const bool isVisible = next != entt::null && m_Hierarchy.HasLine(GetScene(), next);
		Select(isVisible ? std::vector{ next } : std::vector<entt::entity>());
		if (isVisible)
			m_Hierarchy.ShowMain(GetScene(), m_Selection);
	}

	// Chapter 72
	void EntityCommands::Add(const std::vector<std::string>& assets, entt::entity parent, entt::entity before)
	{
		EditResult all;
		for (const std::string& asset : assets)
		{
			const EditResult result = CreateFromAsset(GetScene(), asset, parent, GetNewPlace(m_Viewport.GetCameraPlace(), Options), Options);
			if (!result.Fault.empty())
				all.Fault = result.Fault;
			if (before != entt::null)
				MoveEntities(GetScene(), result.Entities, parent, before, false);
			all.Entities.insert(all.Entities.end(), result.Entities.begin(), result.Entities.end());
		}
		Show(all);
	}

	void EntityCommands::Show(const EditResult& result)
	{
		if (!result.Fault.empty())
			m_ShowFault(result.Fault);
		if (result.Entities.empty()) return;
		Select(result.Entities);
		m_Hierarchy.ShowMain(GetScene(), m_Selection);
	}

	void EntityCommands::Select(const std::vector<entt::entity>& entities)
	{
		m_Selection.Clear();
		for (entt::entity entity : entities)
			m_Selection.Add(GetScene().GetID(entity));
		m_Selection.Update(GetScene());  // The panels ask for it still in this frame
	}

	// ----- Prefabs (Chapter 69c) -----

	entt::entity EntityCommands::GetOuterCopy() const
	{
		const std::vector<entt::entity> copies = VizEngine::GetPrefabCopies(GetScene(), m_Selection.GetMain());
		return !copies.empty() ? copies.back() : entt::null;
	}

	void EntityCommands::RevertParts()
	{
		for (entt::entity entity : m_Selection.GetEntities(GetScene()))
			VizEngine::RevertPart(GetScene(), entity);  // Does nothing with an entity of the scene
	}

	// One file for each copy around the entity, from the inside to the outside
	void EntityCommands::DrawApplyMenu()
	{
		VizEngine::Scene& scene = GetScene();
		const std::vector<entt::entity> copies = VizEngine::GetPrefabCopies(scene, m_Selection.GetMain());
		if (!ImGui::BeginMenu("Apply to", !copies.empty())) return;
		for (entt::entity copy : copies)
		{
			if (!ImGui::MenuItem(VizEngine::GetPrefabPath(scene, copy).c_str(), nullptr, false, VizEngine::IsPrefabComplete(scene, copies.back()))) continue;
			m_Applied = scene.GetID(copy);
			m_Added = {};
			m_IsApplyNew = true;
			m_WithRootValues = false;
		}
		ImGui::EndMenu();
	}

	// The same for an entity of the scene that is directly below a copy (Chapter 69d)
	void EntityCommands::DrawAddMenu()
	{
		VizEngine::Scene& scene = GetScene();
		const entt::entity entity = m_Selection.GetMain();
		const bool isPart = entity == entt::null || scene.GetRegistry().all_of<VizEngine::PrefabPart>(entity);
		const std::vector<entt::entity> copies = isPart ? std::vector<entt::entity>() : VizEngine::GetPrefabCopies(scene, scene.GetParent(entity));
		if (!ImGui::BeginMenu("Add to", !copies.empty())) return;
		for (entt::entity copy : copies)
		{
			if (!ImGui::MenuItem(VizEngine::GetPrefabPath(scene, copy).c_str(), nullptr, false, VizEngine::IsPrefabComplete(scene, copies.back()))) continue;
			m_Applied = scene.GetID(copy);
			m_Added = scene.GetID(entity);
			m_IsApplyNew = true;
		}
		ImGui::EndMenu();
	}

	// Only for a copy that is not inside another one. The link of the others is in a prefab file
	void EntityCommands::DrawOtherFileMenu()
	{
		VizEngine::Scene& scene = GetScene();
		const entt::entity copy = GetOuterCopy();
		if (!ImGui::BeginMenu("Use Another File", copy != entt::null && VizEngine::IsPrefabMissing(scene, copy))) return;
		if (ImGui::IsWindowAppearing())
			m_Prefabs = ListPrefabs();
		m_Missing = VizEngine::GetPrefabPath(scene, copy);
		for (const std::string& path : m_Prefabs)
		{
			if (path == m_Missing || !ImGui::MenuItem(path.c_str())) continue;
			m_Other = path;
			m_Result = VizEngine::CheckOtherPrefab(scene, m_Missing, path);
			m_IsOtherNew = true;
		}
		ImGui::EndMenu();
	}

	void EntityCommands::DrawOtherFileQuestion(const Theme& theme)
	{
		if (std::exchange(m_IsOtherNew, false))
			ImGui::OpenPopup("Use Another File?");
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetWorkCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		if (!ImGui::BeginPopupModal("Use Another File?", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings)) return;

		ImGui::Text("Use %s", m_Other.c_str());
		ImGui::Text("instead of %s?", m_Missing.c_str());
		ImGui::Text("Copies in this scene: %d", m_Result.Copies);
		const ImVec4 warning(theme.Warning.x, theme.Warning.y, theme.Warning.z, 1.0f);
		if (m_Result.References > 0)
			ImGui::TextColored(m_Result.FoundReferences < m_Result.References ? warning : ImGui::GetStyleColorVec4(ImGuiCol_Text),
				"References to missing parts: %d. This file has %d of them.", m_Result.References, m_Result.FoundReferences);
		if (m_Result.LostParts > 0)
			ImGui::TextColored(warning, "Changed parts that this file does not have: %d. Their changes will be lost.", m_Result.LostParts);
		ImGui::Spacing();

		const bool isDone = ImGui::Button("Use It") || (ImGui::IsKeyPressed(ImGuiKey_Enter, false) && !ImGui::IsAnyItemFocused());
		ImGui::SetItemDefaultFocus();
		ImGui::SameLine();
		const bool isCancelled = ImGui::Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
		if (isDone && !VizEngine::UseOtherPrefab(GetScene(), m_Missing, m_Other))
			m_ShowFault(m_Other + " cannot be used. The console says why.");
		if (isDone || isCancelled)
			ImGui::CloseCurrentPopup();
		ImGui::EndPopup();
	}

	// Not the copy itself
	static int CountOthers(const VizEngine::Scene& scene, const std::string& path)
	{
		int others = -1;
		for (entt::entity copy : scene.GetRegistry().view<VizEngine::PrefabCopy>())
			others += VizEngine::GetPrefabPath(scene, copy) == path;
		return others;
	}

	void EntityCommands::DrawApplyQuestion(const Theme& theme)
	{
		// The part after ### tells ImGui that both titles belong to one popup
		const bool isAdding = m_Added != VizEngine::UUID();  // Chapter 69d
		const char* title = isAdding ? "Add?###Apply" : "Apply?###Apply";
		if (std::exchange(m_IsApplyNew, false))
			ImGui::OpenPopup(title);
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetWorkCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		if (!ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings)) return;

		VizEngine::Scene& scene = GetScene();
		const entt::entity root = scene.Find(m_Applied);
		const std::string path = root != entt::null ? VizEngine::GetPrefabPath(scene, root) : "";
		const entt::entity added = isAdding ? scene.Find(m_Added) : entt::null;
		const entt::entity written = isAdding ? added : root;
		ImGui::Text("Write \"%s\" into %s?", written != entt::null ? GetName(scene, written).c_str() : "", path.c_str());
		ImGui::Text("Other copies in this scene that follow: %d", CountOthers(scene, path));

		// They belong to this copy, so the file gets them only on request (Chapter 60b)
		if (const std::vector<std::string> values = VizEngine::GetOwnValues(scene, root); !isAdding && !values.empty())
		{
			ImGui::Checkbox("Also the values of its root:", &m_WithRootValues);
			for (const std::string& value : values)
				ImGui::BulletText("%s", value.c_str());
		}
		ImGui::TextColored(ImVec4(theme.Warning.x, theme.Warning.y, theme.Warning.z, 1.0f), "This overwrites the file.");
		ImGui::Spacing();

		const bool isDone = ImGui::Button(isAdding ? "Add" : "Apply") || (ImGui::IsKeyPressed(ImGuiKey_Enter, false) && !ImGui::IsAnyItemFocused());
		ImGui::SetItemDefaultFocus();
		ImGui::SameLine();
		const bool isCancelled = ImGui::Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
		if (isDone)
			m_History.WillWrite(path);  // Chapter 70e
		if (isDone && !(isAdding ? VizEngine::AddToPrefab(scene, added, root) : VizEngine::ApplyToPrefab(scene, root, m_WithRootValues)))
			m_ShowFault("The prefab was not written. The console says why.");
		else if (isDone && isAdding)
			Select({ added });  // The selection knows IDs, and a part has another one
		if (isDone || isCancelled || root == entt::null || written == entt::null)
			ImGui::CloseCurrentPopup();
		ImGui::EndPopup();
	}

	// ----- One value, and a new prefab (Chapter 70b) -----

	void EntityCommands::Apply(const ChangeLine& change, entt::entity copy)
	{
		if (!CanWriteFiles)
		{
			m_ShowFault("Prefab files cannot change while the game plays. Keep the changes, and apply them after the stop.");  // Chapter 71f
			return;
		}
		m_Value = change.Value;
		m_ValueName = change.Name;
		m_ValueEntity = GetScene().GetID(change.Entity);
		m_ValueCopy = GetScene().GetID(copy);
		m_GonePart = change.Gone;
		if (Options.AskBeforeApply)
			m_IsValueNew = true;
		else
			ApplyNow();
	}

	void EntityCommands::ApplyNow()
	{
		VizEngine::Scene& scene = GetScene();
		const entt::entity entity = scene.Find(m_ValueEntity), copy = scene.Find(m_ValueCopy);
		m_History.WillWrite(VizEngine::GetPrefabPath(scene, copy));  // Chapter 70e
		const bool isDone = !m_Value.empty() ? VizEngine::ApplyValue(scene, entity, copy, m_Value) : VizEngine::ApplyRemoval(scene, copy, m_GonePart);
		if (!isDone)
			m_ShowFault("The prefab was not written. The console says why.");
	}

	void EntityCommands::DrawValueQuestion(const Theme& theme)
	{
		if (std::exchange(m_IsValueNew, false))
			ImGui::OpenPopup("Apply One Change?");
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetWorkCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		if (!ImGui::BeginPopupModal("Apply One Change?", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings)) return;

		VizEngine::Scene& scene = GetScene();
		const entt::entity entity = scene.Find(m_ValueEntity), copy = scene.Find(m_ValueCopy);
		const bool isThere = entity != entt::null && copy != entt::null;
		const std::string path = isThere ? VizEngine::GetPrefabPath(scene, copy) : "";
		const ImVec4 warning(theme.Warning.x, theme.Warning.y, theme.Warning.z, 1.0f);
		if (m_Value.empty())
			ImGui::Text("Take \"%s\" out of %s, with everything below it?", m_ValueName.c_str(), path.c_str());
		else if (isThere)
		{
			ImGui::Text("Write %s of \"%s\" into %s?", DescribeValue(m_Value).c_str(), m_ValueName.c_str(), path.c_str());
			if (const VizEngine::ValueTexts texts = VizEngine::GetValueTexts(scene, entity, copy, m_Value); !texts.InFile.empty() || !texts.InCopy.empty())
			{
				ImGui::BulletText("In the file: %s", texts.InFile.c_str());
				ImGui::BulletText("New: %s", texts.InCopy.c_str());
			}
			if (const std::string other = VizEngine::FindOtherValue(scene, entity, copy, m_Value); !other.empty())
				ImGui::TextColored(warning, "%s has its own value for this, so nothing changes there.", other.c_str());
		}
		ImGui::Text("Other copies in this scene that follow: %d", CountOthers(scene, path));
		ImGui::TextColored(warning, "This changes the file.");
		ImGui::Spacing();

		bool isQuiet = !Options.AskBeforeApply;
		if (ImGui::Checkbox("Do not ask again", &isQuiet))
			Options.AskBeforeApply = !isQuiet;
		const bool isDone = ImGui::Button("Apply") || (ImGui::IsKeyPressed(ImGuiKey_Enter, false) && !ImGui::IsAnyItemFocused());
		ImGui::SetItemDefaultFocus();
		ImGui::SameLine();
		const bool isCancelled = ImGui::Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
		if (isDone && isThere)
			ApplyNow();
		if (isDone || isCancelled || !isThere)
			ImGui::CloseCurrentPopup();
		ImGui::EndPopup();
	}

	void EntityCommands::SaveAsPrefab()
	{
		const entt::entity main = m_Selection.GetMain();
		if (const std::string fault = CheckNewPrefab(GetScene(), main); !fault.empty())
		{
			m_ShowFault(fault);
			return;
		}
		m_NewPrefab = GetScene().GetID(main);
		m_Place.Open("assets/prefabs", GetName(GetScene(), main), ".prefab");
		m_IsPlaceNew = true;
	}

	void EntityCommands::DrawSaveAsPrefab()
	{
		if (std::exchange(m_IsPlaceNew, false))
			ImGui::OpenPopup("Save as Prefab");
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetWorkCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		if (!ImGui::BeginPopupModal("Save as Prefab", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings)) return;

		// Never over another prefab, because its copies would become something else
		m_Place.Draw();
		const bool canSave = m_Place.IsValid() && !m_Place.Exists();
		ImGui::BeginDisabled(!canSave);
		const bool isDone = ImGui::Button("Save") || (canSave && ImGui::IsKeyPressed(ImGuiKey_Enter, false));
		ImGui::EndDisabled();
		ImGui::SameLine();
		const bool isCancelled = ImGui::Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
		const entt::entity entity = GetScene().Find(m_NewPrefab);
		if (isDone)
			m_History.WillWrite(m_Place.GetPath());  // Chapter 70e
		if (isDone && !VizEngine::SaveAsPrefab(GetScene(), entity, m_Place.GetPath()))
			m_ShowFault("The prefab was not written. The console says why.");
		if (isDone || isCancelled || entity == entt::null)
			ImGui::CloseCurrentPopup();
		ImGui::EndPopup();
	}

	// ----- Prefabs from entities that were dropped on a folder (Chapter 72h) -----

	std::string EntityCommands::CheckPrefabs(const std::vector<entt::entity>& entities) const
	{
		for (entt::entity entity : entities)
		{
			if (!GetScene().GetRegistry().valid(entity)) return "The entity is gone.";
			if (const std::string fault = CheckNewPrefab(GetScene(), entity); !fault.empty())
				return entities.size() == 1 ? fault : GetName(GetScene(), entity) + ": " + fault;
		}
		return "";
	}

	void EntityCommands::MakePrefabs(const std::vector<entt::entity>& entities, const std::string& folder)
	{
		std::string last;
		for (entt::entity entity : entities)
		{
			const std::string name = GetName(GetScene(), entity);  // It can be anything
			const std::string path = FindFreeName(folder + "/" + (CheckFileName(name).empty() ? name : "new prefab") + ".prefab");
			m_History.WillWrite(path);  // Undo takes the file back
			if (VizEngine::SaveAsPrefab(GetScene(), entity, path)) last = path;
			else m_ShowFault("The prefab was not written. The console says why.");
		}
		if (!last.empty()) ShowAsset(last);
	}

	// ----- Menus -----

	void EntityCommands::DrawPrefabs()
	{
		if (!ImGui::BeginMenu("Prefab")) return;
		if (ImGui::IsWindowAppearing())
			m_Prefabs = ListPrefabs();
		if (m_Prefabs.empty())
			ImGui::TextDisabled("The project has none");
		for (const std::string& path : m_Prefabs)
		{
			if (ImGui::MenuItem(path.c_str()))
				Show(CreateFromPrefab(GetScene(), path, m_IsBelow ? m_Selection.GetMain() : entt::null, GetNewPlace(m_Viewport.GetCameraPlace(), Options), Options));
		}
		ImGui::EndMenu();
	}

	void EntityCommands::DrawFileMenus()
	{
		if (!CanWriteFiles) return;  // Chapter 71f
		DrawApplyMenu();
		DrawAddMenu();
		DrawOtherFileMenu();
	}

	void EntityCommands::DrawMenu(const std::vector<Command>& commands, bool isOnLine)
	{
		m_IsBelow = isOnLine;
		if (ImGui::BeginMenu(isOnLine ? "Create Below" : "Create"))
		{
			DrawMenuItems(commands, "Create");
			DrawPrefabs();
			ImGui::EndMenu();
		}
		m_IsBelow = false;
		ImGui::Separator();
		DrawMenuItems(commands, "Edit");
		ImGui::Separator();
		if (ImGui::BeginMenu("Visibility##Menu"))  // Chapter 71c
		{
			DrawMenuItems(commands, "Visibility");
			ImGui::EndMenu();
		}
		const entt::entity main = m_Selection.GetMain();
		if (main == entt::null) return;
		ImGui::Separator();
		if (!ImGui::BeginMenu("Prefab##Copy")) return;
		DrawMenuItems(commands, "Prefab");
		DrawFileMenus();
		ImGui::EndMenu();
	}

	void EntityCommands::Draw(const Theme& theme)
	{
		if (ImGui::BeginMainMenuBar())
		{
			if (ImGui::BeginMenu("Create"))
			{
				DrawPrefabs();
				ImGui::EndMenu();
			}
			if (ImGui::BeginMenu("Prefab"))
			{
				DrawFileMenus();
				ImGui::EndMenu();
			}
			ImGui::EndMainMenuBar();
		}
		DrawDeleteQuestion(theme);
		DrawApplyQuestion(theme);
		DrawOtherFileQuestion(theme);
		DrawValueQuestion(theme);
		DrawSaveAsPrefab();
	}

	void EntityCommands::DrawDeleteQuestion(const Theme& theme)
	{
		if (std::exchange(m_IsQuestionNew, false))
			ImGui::OpenPopup("Delete?");
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetWorkCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		if (!ImGui::BeginPopupModal("Delete?", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings)) return;

		// Asked again in each frame, because the scene can come anew behind the popup
		VizEngine::Scene& scene = GetScene();
		const std::vector<entt::entity> entities = m_Selection.GetOutermost(scene);
		const Loss loss = CountLoss(scene, entities);
		const int below = loss.Entities - static_cast<int>(entities.size());
		if (entities.size() == 1)
			ImGui::Text("Delete \"%s\"?", GetName(scene, entities.front()).c_str());
		else
			ImGui::Text("Delete %zu entities?", entities.size());
		if (below > 0)
			ImGui::Text("With %d more below.", below);

		const ImVec4 warning(theme.Warning.x, theme.Warning.y, theme.Warning.z, 1.0f);
		if (loss.References > 0)
			ImGui::TextColored(warning, "Other entities refer to them. %d of these references will be empty.", loss.References);
		if (loss.HasActiveCamera)
			ImGui::TextColored(warning, "The camera of the scene is among them. Without one, the game shows nothing.");
		ImGui::Spacing();

		bool isQuiet = !Options.AskBeforeDelete;
		if (ImGui::Checkbox("Do not ask again", &isQuiet))
			Options.AskBeforeDelete = !isQuiet;
		const bool isDone = ImGui::Button(m_IsCut ? "Cut" : "Delete")
			|| (ImGui::IsKeyPressed(ImGuiKey_Enter, false) && !ImGui::IsAnyItemFocused());  // Else Enter belongs to that one
		ImGui::SetItemDefaultFocus();
		ImGui::SameLine();
		const bool isCancelled = ImGui::Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
		if (isDone && !entities.empty())
			DeleteNow();
		if (isDone || isCancelled || entities.empty())
			ImGui::CloseCurrentPopup();
		ImGui::EndPopup();
	}
}
