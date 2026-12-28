// Editor/src/EntityCommands.cpp

#include "EntityCommands.h"

#include "Core/HierarchyLines.h"
#include "Core/SceneDocument.h"

#include <VizEngine/Core/Components.h>
#include <VizEngine/Core/SceneFile.h>
#include <VizEngine/Core/SceneRuntime.h>
#include <VizEngine/Engine.h>

#include <utility>

namespace Editor
{
	static VizEngine::Scene& GetScene() { return VizEngine::Engine::Get().GetSceneRuntime().GetScene(); }

	EntityCommands::EntityCommands(Selection& selection, HierarchyPanel& hierarchy, const ViewportPanel& viewport, std::function<void(const std::string&)> showFault)
		: m_Selection(selection), m_Hierarchy(hierarchy), m_Viewport(viewport), m_ShowFault(std::move(showFault))
	{
	}

	void EntityCommands::AddCommands(std::vector<Command>& commands)
	{
		const auto isSelected = [this] { return m_Selection.GetMain() != entt::null; };
		const auto canChange = [this] { return m_Selection.GetMain() != entt::null && CheckChange(GetScene(), m_Selection.GetMain()).empty(); };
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
		commands.push_back({ "Edit", "Rename", "F2", [this] { m_Hierarchy.StartRenaming(GetScene(), m_Selection.GetMain()); }, {}, canChange });
		commands.push_back({ "Edit", "Delete", "Delete", [this] { Delete(false); }, {}, isSelected });
		commands.push_back({ "Edit", "Use as the Camera of the Scene", "", [this] { GetScene().SetActiveCamera(m_Selection.GetMain()); }, {}, isOtherCamera });

		static constexpr std::pair<const char*, NewEntity> kinds[] = {
			{ "Empty", NewEntity::Empty }, { "Cube", NewEntity::Cube }, { "Sphere", NewEntity::Sphere }, { "Plane", NewEntity::Plane },
			{ "Light", NewEntity::Light }, { "Sun", NewEntity::Sun }, { "Camera", NewEntity::Camera }, { "Sky", NewEntity::Sky } };
		for (const auto& [name, kind] : kinds)
			commands.push_back({ "Create", name, "", [this, kind = kind] { Create(kind); } });
	}

	void EntityCommands::DescribeOptions(VizEngine::FieldFile& file)
	{
		file.AddGroup("Editing", Options)
			.Field("Ask Before Deleting", &EditingOptions::AskBeforeDelete)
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
		const std::string fault = !loss.Fault.empty() ? loss.Fault : isCut ? CheckCopy(scene, entities) : "";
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
		const entt::entity next = DeleteEntities(GetScene(), m_Selection.GetOutermost(GetScene()));

		// Nothing that the user cannot see, because the next Delete would hit it
		const bool isVisible = next != entt::null && m_Hierarchy.HasLine(GetScene(), next);
		Select(isVisible ? std::vector{ next } : std::vector<entt::entity>());
		if (isVisible)
			m_Hierarchy.ShowMain(GetScene(), m_Selection);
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
			ImGui::EndMainMenuBar();
		}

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
		if (!m_IsCut)
			ImGui::TextDisabled("This cannot be undone.");
		ImGui::Spacing();

		bool isQuiet = !Options.AskBeforeDelete;
		if (ImGui::Checkbox("Do not ask again", &isQuiet))
			Options.AskBeforeDelete = !isQuiet;
		const bool isDone = ImGui::Button(m_IsCut ? "Cut" : "Delete")
			|| (ImGui::IsKeyPressed(ImGuiKey_Enter, false) && !ImGui::IsAnyItemFocused());  // Else Enter belongs to that one
		ImGui::SetItemDefaultFocus();
		ImGui::SameLine();
		const bool isCancelled = ImGui::Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
		if (isDone && !entities.empty() && loss.Fault.empty())
			DeleteNow();
		if (isDone || isCancelled || entities.empty())
			ImGui::CloseCurrentPopup();
		ImGui::EndPopup();
	}
}
