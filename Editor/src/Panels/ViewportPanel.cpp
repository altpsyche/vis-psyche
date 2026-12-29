// Editor/src/Panels/ViewportPanel.cpp

#define IMGUI_DEFINE_MATH_OPERATORS  // For + with ImVec2
#include "ViewportPanel.h"
#include "AssetDrag.h"
#include "Commands.h"
#include "Core/IconImage.h"
#include "Core/SceneStatistics.h"
#include "Core/Surfaces.h"
#include "HierarchyPanel.h"
#include "Icons.h"
#include "PanelWindow.h"

#include <VizEngine/Core/Assets.h>
#include <VizEngine/Core/Components.h>
#include <VizEngine/Core/Input.h>
#include <VizEngine/Core/Paths.h>
#include <VizEngine/Engine.h>
#include <VizEngine/GUI/Inspector.h>
#include <VizEngine/GUI/UIManager.h>
#include <VizEngine/OpenGL/Texture.h>
#include <VizEngine/Renderer/EntityShapes.h>
#include <VizEngine/Renderer/SceneRenderer.h>

#include <imgui.h>
#include <imgui_internal.h>  // Items without keyboard
#include <spdlog/fmt/fmt.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace Editor
{
	using VizEngine::Engine;
	using VizEngine::Input;

	// Two projects can both have an assets/scenes/main.scene, so the whole path (Chapter 67c)
	static std::string GetPlaceName(const std::string& scene)
	{
		return VizEngine::Paths::ToUtf8(VizEngine::Paths::Resolve(scene));
	}

	// Chapter 71d
	static glm::vec2 ToGlm(const ImVec2& point)
	{
		return { point.x, point.y };
	}

	void ViewportPanel::Create(const EditingOptions& editing, std::function<void(const std::string&)> showFault)
	{
		m_Editing = &editing;  // Chapter 71e
		m_ShowFault = std::move(showFault);
		m_View = &Engine::Get().AddView(Name, 0, 0);  // Draw() knows the size
		m_Preview = &Engine::Get().AddView("Preview", 0, 0);  // Chapter 71g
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

	// Chapter 72d
	void ViewportPanel::RenameScene(const std::string& path, const std::string& newPath)
	{
		EditorCamera camera;
		const glm::vec3 position = camera.Place.Position;
		const std::filesystem::path places = VizEngine::Paths::GetUserFile(".cameras.json");
		VizEngine::FieldFile before(places), after(places);
		camera.DescribePlace(before, GetPlaceName(path));
		before.Read();
		if (camera.Place.Position == position) return;  // Nobody has moved the camera in this scene
		camera.DescribePlace(after, GetPlaceName(newPath));
		after.Save();
	}

	void ViewportPanel::GoToSceneCamera(VizEngine::Scene& scene)
	{
		const entt::entity entity = scene.GetActiveCamera();
		const auto* lens = scene.GetRegistry().valid(entity) ? scene.GetRegistry().try_get<VizEngine::CameraLens>(entity) : nullptr;
		if (!lens) return;
		scene.UpdateWorldTransforms();
		m_Camera.MoveTo(scene.GetCamera(entity, 1.0f), lens->NearPlane, lens->FarPlane);
	}

	bool ViewportPanel::Update(VizEngine::Scene& scene, Selection& selection, const Theme& theme)
	{
		// The mouse has left the picture, or the drag is over (Chapter 72)
		if (!std::exchange(m_IsAssetHere, false))
			m_Object.Remove(scene);

		// Chapter 71
		const bool isChanged = std::exchange(m_WasListUsed, false) | ApplyAnswer(scene, selection) | UpdateCopy(scene, selection);
		if (isChanged)
			selection.Update(scene);
		m_View->Selected = selection.GetEntities(scene);
		if (const auto main = std::find(m_View->Selected.begin(), m_View->Selected.end(), selection.GetMain()); main != m_View->Selected.end())
			std::iter_swap(main, m_View->Selected.end() - 1);
		m_View->Pointed = m_Pointed;
		VizEngine::OutlineLook& look = Engine::Get().GetSceneRenderer().GetSelection()->Look;
		look.Main = glm::vec4(theme.Outline, 1.0f);
		look.Others = glm::vec4(0.65f * theme.Outline, 1.0f);
		look.Pointed = glm::vec4(theme.Pointed, 0.7f);
		look.Width = Selecting.OutlineWidth;
		look.HiddenOpacity = Selecting.HiddenOpacity;

		// Not the time of the game, which can stand still (Chapter 63). The clock can be held as a whole (Chapter 71f)
		m_Camera.Update(ReadInput(scene, selection), std::min(Engine::Get().GetDeltaTime(), static_cast<float>(VizEngine::GameClock::MaxFrameTime)));

		// Before the picture, or the object would be one frame behind its handles (Chapter 71d)
		UpdateDrag(scene, selection);

		// Without a camera, the engine draws no picture for this view (Chapter 67)
		if (m_IsVisible)
			m_View->ActiveCamera = m_Camera.GetCamera(static_cast<float>(m_View->Width) / m_View->Height);
		return isChanged;
	}

	CameraInput ViewportPanel::ReadInput(const VizEngine::Scene& scene, const Selection& selection)
	{
		// It begins with a press on the picture, and ends when the button is up, wherever the cursor is
		const ImGuiIO& io = ImGui::GetIO();
		const bool canBegin = m_IsHovered && !Handles.GetDragged();  // Chapter 71d
		if (canBegin && !m_IsShifting && !m_IsOrbiting && !io.KeyCtrl && ImGui::IsMouseClicked(ImGuiMouseButton_Right))
		{
			m_IsFlying = true;
			ImGui::SetWindowFocus(GetWindowName(Name, m_IsWhole).c_str());  // Or a text field would get the keys too
		}
		if (canBegin && !m_IsFlying && !m_IsOrbiting && ImGui::IsMouseClicked(ImGuiMouseButton_Middle))
			m_IsShifting = true;
		if (canBegin && !m_IsFlying && !m_IsShifting && io.KeyAlt && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
			m_IsOrbiting = true;  // Chapter 71
		m_IsFlying = m_IsFlying && ImGui::IsMouseDown(ImGuiMouseButton_Right);
		m_IsShifting = m_IsShifting && ImGui::IsMouseDown(ImGuiMouseButton_Middle);
		m_IsOrbiting = m_IsOrbiting && ImGui::IsMouseDown(ImGuiMouseButton_Left);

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
		if (m_IsHovered || m_IsFlying || m_IsOrbiting)
			input.Wheel = io.MouseWheel;

		// Chapter 71
		input.Orbiting = m_IsOrbiting;
		if (m_IsOrbiting)
			input.Turn = Input::GetMouseDelta();
		input.WheelToPivot = !m_IsFlying && io.KeyAlt && input.Wheel != 0.0f;
		if (input.Orbiting || input.WheelToPivot)
		{
			if (const auto box = GetWorldBox(scene, selection.GetEntities(scene)))
				input.Pivot = box->Center;
		}
		return input;
	}

	// ----- Dragging (Chapter 71e) -----

	static bool IsCancelled()
	{
		return ImGui::IsKeyPressed(ImGuiKey_Escape) || ImGui::IsMouseClicked(ImGuiMouseButton_Right);
	}

	void ViewportPanel::UpdateDrag(VizEngine::Scene& scene, const Selection& selection)
	{
		if (!m_IsVisible)
			Handles.End();
		if (!Handles.GetDragged()) return;
		if (IsCancelled())
			return Handles.Cancel(scene);
		if (m_WantsCopy) return;  // Or the original would move

		ReadTyping();
		const GizmoView view = GetGizmoView();
		const glm::vec2 mouse = ToGlm(ImGui::GetMousePos());
		std::optional<Surface> surface;
		if (Handles.NeedsSurface())
			surface = SurfaceFinder(scene, selection.GetOutermost(scene), m_View->Hidden).Find(view.GetRay(mouse));
		Handles.Drag(scene, view, mouse, Handles.Options.Steps != ImGui::GetIO().KeyCtrl, surface);
		if (ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false))
			Handles.End();  // Whatever the mouse does until the button is up
	}

	void ViewportPanel::ReadTyping()
	{
		for (const ImWchar letter : ImGui::GetIO().InputQueueCharacters)
		{
			if (letter < 128)
				Handles.Type(static_cast<char>(letter));
		}
		if (ImGui::IsKeyPressed(ImGuiKey_Backspace))
			Handles.EraseLetter();
		if (ImGui::IsKeyPressed(ImGuiKey_Tab, false))
			Handles.TypeNextAxis();
	}

	// Copies stand where the originals are, so the same drag goes on with them. Returns true after the drag, because the
	// hierarchy takes the keyboard when it shows the selection, and ImGui would let go of the handle
	bool ViewportPanel::UpdateCopy(VizEngine::Scene& scene, Selection& selection)
	{
		const auto select = [&](const std::vector<VizEngine::UUID>& ids)
		{
			selection.Clear();
			for (const VizEngine::UUID& id : ids)
				selection.Add(id);
			selection.Update(scene);
		};
		if (!Handles.GetDragged())
		{
			m_WantsCopy = false;
			return !std::exchange(m_Originals, {}).empty();
		}
		if (IsCancelled())
		{
			if (m_Originals.empty()) return false;
			DeleteEntities(scene, selection.GetOutermost(scene));
			Handles.End();
			select(std::exchange(m_Originals, {}));
			return true;
		}

		// Not after a click that has moved nothing. Nobody would see that there are two now
		if (!m_WantsCopy || (!ImGui::IsMouseDragPastThreshold(ImGuiMouseButton_Left, 4.0f) && ImGui::GetIO().InputQueueCharacters.empty()))
			return false;
		m_WantsCopy = false;
		const GizmoHandle handle = *Handles.GetDragged();
		Handles.End();
		const std::vector<entt::entity> entities = selection.GetOutermost(scene);
		const entt::entity main = selection.GetMain();
		const EditResult result = DuplicateEntities(scene, entities, *m_Editing);
		if (!result.Fault.empty())
		{
			m_ShowFault(result.Fault);
			return false;
		}

		// The copy of the main entity becomes the main one. The last one counts
		std::vector<VizEngine::UUID> copies;
		for (entt::entity copy : result.Entities)
			copies.push_back(scene.GetID(copy));
		const auto place = std::find(entities.begin(), entities.end(), main) - entities.begin();
		if (place < static_cast<std::ptrdiff_t>(copies.size()))
			std::swap(copies[place], copies.back());
		m_Originals.clear();
		for (entt::entity entity : selection.GetEntities(scene))
		{
			if (entity != main)
				m_Originals.push_back(scene.GetID(entity));
		}
		m_Originals.push_back(scene.GetID(main));

		select(copies);
		Handles.Update(scene, selection, m_View->Hidden, GetGizmoView());
		Handles.Begin(handle, ToGlm(ImGui::GetIO().MouseClickedPos[ImGuiMouseButton_Left]), GetCorners(scene, selection.GetOutermost(scene)));
		return false;
	}

	// ----- Assets (Chapter 72) -----

	// Right after HandleMouse(), whose button is still the last item
	void ViewportPanel::TakeAsset(VizEngine::Scene& scene)
	{
		const std::vector<std::string> ids = GetDraggedAssets();
		if (ids.empty() || !ImGui::BeginDragDropTarget()) return;
		const std::string& id = ids.front();
		const AssetKind kind = GetAssetKind(id);
		const ImGuiPayload* payload = nullptr;
		if (CanCreateFrom(id) || kind == AssetKind::Material || kind == AssetKind::Sky)
			payload = ImGui::AcceptDragDropPayload(AssetPayload, ImGuiDragDropFlags_AcceptBeforeDelivery | ImGuiDragDropFlags_AcceptNoDrawDefaultRect);
		if (payload && !CanAddAssets)
			ShowDropFault(NoAssetsInGame);
		else if (payload && kind == AssetKind::Material)
			TakeMaterial(scene, id, payload->IsDelivery());
		else if (payload && kind == AssetKind::Sky)
		{
			if (const std::string fault = payload->IsDelivery() ? UseSky(scene, id) : ""; !fault.empty())
				m_ShowFault(fault);
		}
		else if (payload)
		{
			m_IsAssetHere = true;
			const std::string fault = m_Object.Move(scene, id, GetGizmoView().GetRay(ToGlm(ImGui::GetMousePos())), Grid.Height, m_View->Hidden,
				Handles.Options, Handles.Options.Steps != ImGui::GetIO().KeyCtrl, *m_Editing);
			if (payload->IsDelivery())
				OnDropped(m_Object.Drop(scene));
			else if (!fault.empty())
				ShowDropFault(fault);
			else if (ids.size() > 1)
				ShowDropFault("Only this one. The hierarchy takes several.");
		}
		ImGui::EndDragDropTarget();
	}

	// Chapter 72e
	void ViewportPanel::Place(VizEngine::Scene& scene, const std::string& id, const glm::vec2& mouse)
	{
		DraggedObject object;
		object.Move(scene, id, GetGizmoView().GetRay(mouse), Grid.Height, m_View->Hidden, Handles.Options, Handles.Options.Steps, *m_Editing);
		OnDropped(object.Drop(scene));
	}

	// The object below the mouse gets it. A locked one lets it through, like a click
	void ViewportPanel::TakeMaterial(VizEngine::Scene& scene, const std::string& id, bool isDropped)
	{
		entt::sparse_set ignored;
		for (const entt::sparse_set* entities : { &m_View->Hidden, &m_View->Locked })
			for (entt::entity entity : *entities)
				if (!ignored.contains(entity)) ignored.push(entity);
		const auto surface = SurfaceFinder(scene, {}, ignored).Find(GetGizmoView().GetRay(ToGlm(ImGui::GetMousePos())));
		if (!surface) return;
		m_Pointed = surface->Entity;
		if (isDropped)
			scene.GetRegistry().get<VizEngine::MeshRenderer>(surface->Entity).Surface = VizEngine::Assets::GetMaterial(id);
	}

	// ----- Helpers (Chapter 71b) -----

	void ViewportPanel::AddHelpers(const VizEngine::Scene& scene, const Visibility& visibility, const Theme& theme)
	{
		// Chapter 71c
		for (auto [mine, theirs] : { std::pair{ &m_View->Hidden, Mark::Hidden }, std::pair{ &m_View->Locked, Mark::Locked } })
		{
			const entt::sparse_set& entities = visibility.GetEntities(theirs);
			mine->clear();
			mine->push(entities.begin(), entities.end());
		}
		VizEngine::DrawEntityShapes(*m_View, scene, m_View->Selected, Options.ShowShapes, 16.0f / 9.0f,
			&Engine::Get().GetSceneRenderer(), true);
		UpdateIcons(scene, theme);
		UpdatePreview(scene);  // Chapter 71g
		m_View->Grid.reset();
		if (Grid.Show)
			m_View->Grid = VizEngine::GridLook{ theme.Grid, Grid.Opacity, Grid.Step, Grid.LinesPerStep, Grid.Height, Grid.Distance };
	}

	void ViewportPanel::UpdateIcons(const VizEngine::Scene& scene, const Theme& theme)
	{
		VizEngine::IconLook& look = Engine::Get().GetSceneRenderer().GetIcons()->Look;
		look.Size = Icons.Size * ImGui::GetIO().DisplayFramebufferScale.y * Options.Resolution / 100.0f;
		look.HiddenOpacity = Icons.HiddenOpacity;

		// A new build of the game can bring new icons, and the engine makes a new renderer for it, without our image
		const bool isLost = !look.Image && !m_IconAreas.empty();
		if (std::set<std::string> letters = ListIconLetters(); isLost || letters != m_Letters)
		{
			const IconImage image = MakeIconImage(VizEngine::Paths::Resolve("resources/editor/fonts/FontAwesome6-Solid.ttf"), letters);
			m_Letters = std::move(letters);
			m_IconAreas = image.Areas;
			look.Image.reset();
			if (!image.Areas.empty())
			{
				look.Image = std::make_shared<VizEngine::Texture>(image.Pixels.data(), image.Width, image.Height, 1);
				look.Image->SetName("Icons");
			}
		}

		m_View->Icons.clear();
		for (const EntityIcon& icon : ListIcons(scene, Icons, theme.Text, m_View->Hidden))
		{
			auto area = m_IconAreas.find(icon.Letter);
			if (area == m_IconAreas.end())
				area = m_IconAreas.find(Editor::Icons::Component);  // The font does not have this letter
			if (area != m_IconAreas.end())
				m_View->Icons.push_back({ icon.Position, icon.Entity, glm::vec4(icon.Color, 1.0f), area->second });
		}
	}

	// ----- The selected camera (Chapter 71g) -----

	void ViewportPanel::UpdatePreview(const VizEngine::Scene& scene)
	{
		m_PreviewName.clear();
		const entt::entity main = m_View->Selected.empty() ? entt::null : m_View->Selected.back();
		if (!Options.ShowPreview || !m_IsVisible || !scene.GetRegistry().valid(main)
			|| !scene.GetRegistry().all_of<VizEngine::WorldTransform, VizEngine::CameraLens>(main)) return;

		m_Preview->Width = std::max(m_View->Width * Options.PreviewSize / 100, 1);
		m_Preview->Height = std::max(static_cast<int>(m_Preview->Width / PreviewRatio), 1);
		m_Preview->ActiveCamera = scene.GetCamera(main, PreviewRatio);
		m_PreviewName = GetName(scene, main);
	}

	void ViewportPanel::DrawPreview(const ImVec2& corner, const ImVec2& size) const
	{
		if (m_PreviewName.empty() || !m_Preview->Picture) return;
		const float space = 0.5f * ImGui::GetFontSize();
		const ImVec2 picture = ImVec2(size.x, size.x / PreviewRatio) * (Options.PreviewSize / 100.0f);
		const ImVec2 end = corner + size - ImVec2(space, space);
		ImDrawList* list = ImGui::GetWindowDrawList();
		// OpenGL counts from the bottom. Only drawn, so a click goes to the scene behind it
		list->AddImage(static_cast<ImTextureID>(m_Preview->Picture->GetID()), end - picture, end, ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
		list->AddRect(end - picture, end, ImGui::GetColorU32(ImGuiCol_Border));
		DrawPictureText(m_PreviewName + "\n", end - picture);
	}

	// ----- Selecting (Chapter 71) -----

	void ViewportPanel::Focus(const VizEngine::Scene& scene, const std::vector<entt::entity>& entities)
	{
		if (const auto box = GetWorldBox(scene, entities); box && m_View->Height > 0)
			m_Camera.Focus(*box, static_cast<float>(m_View->Width) / m_View->Height);
	}

	void ViewportPanel::ForgetEntities()
	{
		m_View->ForgetQuestion();
		m_View->Selected.clear();
		m_Reason = Reason::None;
		m_List.clear();
		m_Pointed = entt::null;
		Handles.End();  // Chapter 71d
		m_Originals.clear();  // Chapter 71e
	}

	void ViewportPanel::Ask(Reason reason, const VizEngine::PickArea& area, glm::ivec2 pixel)
	{
		m_Reason = reason;
		m_Pixel = pixel;
		m_View->ForgetQuestion();  // Only the last click counts
		m_View->Question = area;
		const ImGuiIO& io = ImGui::GetIO();
		m_Mode = io.KeyCtrl ? PickMode::Toggle : io.KeyShift ? PickMode::Add : PickMode::Replace;
	}

	bool ViewportPanel::ApplyAnswer(VizEngine::Scene& scene, Selection& selection)
	{
		const auto answer = m_View->TakeAnswer();
		if (!answer) return false;

		const Reason reason = std::exchange(m_Reason, Reason::None);
		entt::entity hit = reason == Reason::Rectangle || reason == Reason::List ? entt::null : FindNearest(*answer, m_Pixel.x, m_Pixel.y);
		if (!scene.GetRegistry().valid(hit))
			hit = entt::null;
		switch (reason)
		{
			case Reason::Click:
				Click(scene, hit, m_Mode, Selecting.PartsAtOnce, selection);
				return true;
			case Reason::Rectangle:
				SelectAll(scene, answer->Entities, m_Mode, Selecting.PartsAtOnce, selection);
				return true;
			case Reason::List:
				m_List = answer->Entities;
				m_OpenList = !m_List.empty();
				return false;
			case Reason::Pointed:
				m_Pointed = hit == entt::null || Selecting.PartsAtOnce ? hit : FindClickTarget(scene, hit, selection);
				return false;
			case Reason::None:
				return false;
		}
		return false;
	}

	void ViewportPanel::HandleMouse(const VizEngine::Scene& scene, const Selection& selection, const ImVec2& corner, const ImVec2& size)
	{
		// ImGui counts from the top, OpenGL from the bottom. And the picture can have fewer pixels than the panel
		const auto toPixel = [&](ImVec2 point)
		{
			return glm::ivec2(std::floor((point.x - corner.x) / size.x * m_View->Width),
				std::floor((1.0f - (point.y - corner.y) / size.y) * m_View->Height));
		};
		const auto around = [&](glm::ivec2 pixel)
		{
			const int reach = Selecting.Reach;
			return VizEngine::PickArea{ pixel.x - reach, pixel.y - reach, 2 * reach + 1, 2 * reach + 1 };
		};
		const ImGuiIO& io = ImGui::GetIO();
		const glm::ivec2 pixel = toPixel(io.MousePos);

		// A button keeps the mouse until it is let go, also outside of the panel. The keyboard does not reach it
		ImGui::SetCursorScreenPos(corner);
		ImGui::PushItemFlag(ImGuiItemFlags_NoNav, true);
		ImGui::SetNextItemAllowOverlap();  // For the button of DrawIsolation() (Chapter 71c)
		ImGui::InvisibleButton("Picture", size);
		ImGui::PopItemFlag();
		m_IsHovered = ImGui::IsItemHovered();

		// A handle comes before the object behind it (Chapter 71d)
		m_PointedHandle = Handles.GetDragged();
		if (!m_PointedHandle && m_IsHovered && !io.KeyAlt && !ImGui::IsMouseDown(ImGuiMouseButton_Right) && !Input::IsCursorCaptured())
			m_PointedHandle = Handles.Find(ToGlm(io.MousePos));
		if (ImGui::IsItemActivated())
		{
			if (m_PointedHandle)
				Handles.Begin(*m_PointedHandle, ToGlm(io.MousePos), GetCorners(scene, selection.GetOutermost(scene)));
			m_WasDragging = Handles.GetDragged().has_value();
			m_WantsCopy = m_WasDragging && io.KeyShift;  // Chapter 71e
		}
		if (Handles.GetDragged())
		{
			// They belong to the number that somebody types, not to the way through the panels (Chapter 71e)
			for (const ImGuiKey key : { ImGuiKey_Tab, ImGuiKey_Enter, ImGuiKey_KeypadEnter })
				ImGui::SetKeyOwner(key, ImGui::GetItemID());
		}

		const ImVec2 start = io.MouseClickedPos[ImGuiMouseButton_Left];
		const bool isRectangle = !m_IsOrbiting && !m_WasDragging && ImGui::IsMouseDragPastThreshold(ImGuiMouseButton_Left, 4.0f);
		if (ImGui::IsItemActive() && isRectangle)
		{
			const ImVec2 end = ImClamp(io.MousePos, corner, corner + size);
			ImDrawList* list = ImGui::GetWindowDrawList();
			list->AddRectFilled(ImMin(start, end), ImMax(start, end), ImGui::GetColorU32(ImGuiCol_TextSelectedBg, 0.4f));
			list->AddRect(ImMin(start, end), ImMax(start, end), ImGui::GetColorU32(ImGuiCol_CheckMark));
		}
		if (ImGui::IsItemActivated())
			m_WasOrbiting = m_IsOrbiting || io.KeyAlt;
		if (ImGui::IsItemDeactivated() && m_WasDragging)
			Handles.End();
		else if (ImGui::IsItemDeactivated() && !m_WasOrbiting)
		{
			if (ImGui::IsMouseDragPastThreshold(ImGuiMouseButton_Left, 4.0f))
			{
				const glm::ivec2 a = toPixel(start), b = toPixel(io.MousePos);
				const glm::ivec2 from = glm::min(a, b), to = glm::max(a, b);
				Ask(Reason::Rectangle, { from.x, from.y, to.x - from.x + 1, to.y - from.y + 1 }, pixel);
			}
			else
				Ask(Reason::Click, around(pixel), pixel);
		}
		else if (m_IsHovered && io.KeyCtrl && ImGui::IsMouseClicked(ImGuiMouseButton_Right) && !ImGui::IsItemActive())
			Ask(Reason::List, { pixel.x, pixel.y, 1, 1, true }, pixel);

		// While the mouse moves, and nobody waits for something else
		const bool isPointing = Selecting.ShowPointed && m_IsHovered && !m_PointedHandle && !ImGui::IsAnyMouseDown() && !Input::IsCursorCaptured();
		if (!isPointing)
			m_Pointed = entt::null;
		else if (!m_View->IsWaiting() && (io.MouseDelta.x != 0.0f || io.MouseDelta.y != 0.0f || pixel != m_Pixel))
			Ask(Reason::Pointed, around(pixel), pixel);
	}

	void ViewportPanel::DrawList(VizEngine::Scene& scene, Selection& selection)
	{
		if (std::exchange(m_OpenList, false))
			ImGui::OpenPopup("Objects");
		if (!ImGui::BeginPopup("Objects")) return;
		m_Pointed = entt::null;
		ImGui::TextDisabled("From front to back");
		for (entt::entity entity : m_List)
		{
			if (!scene.GetRegistry().valid(entity)) continue;
			const entt::entity copy = FindClickTarget(scene, entity, {});
			ImGui::PushID(static_cast<int>(entt::to_integral(entity)));
			std::string name = fmt::format("{}  {}", GetIcon(scene, entity), GetName(scene, entity));
			if (ImGui::MenuItem(name.c_str(), copy != entity ? GetName(scene, copy).c_str() : nullptr, selection.Contains(scene.GetID(entity))))
			{
				if (!ImGui::GetIO().KeyShift)
					selection.Clear();
				selection.Add(scene.GetID(entity));
				m_WasListUsed = true;
			}
			if (ImGui::IsItemHovered())
				m_Pointed = entity;  // So that everybody sees what the name means
			ImGui::PopID();
		}
		ImGui::EndPopup();
	}

	void ViewportPanel::Draw(bool& isOpen, bool isWhole, VizEngine::Scene& scene, Selection& selection, Visibility& visibility,
		const std::vector<Command>& commands, const Theme& theme)
	{
		m_IsVisible = m_IsHovered = false;
		m_IsWhole = isWhole;  // Chapter 71g
		if (!isOpen) return;

		// The picture goes up to the edge
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
		const bool isShown = BeginPanel(Name, isOpen, isWhole, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
		ImGui::PopStyleVar();  // Not for popups and help
		if (isShown)
		{
			if (Handles.Options.ShowToolbar)
				DrawTools(commands);  // Chapter 71d
			const ImVec2 corner = ImGui::GetCursorScreenPos();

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
				m_Corner = ToGlm(corner);
				m_Size = ToGlm(size);
				Handles.Update(scene, selection, m_View->Hidden, GetGizmoView());  // Chapter 71d
				HandleMouse(scene, selection, corner, size);  // Chapter 71
				TakeAsset(scene);  // Chapter 72
				DrawPreview(corner, size);  // Chapter 71g
				DrawHandles(theme);
				DrawIsolation(corner, size, visibility);
			}
			if (FrameColor)  // Chapter 71f
				ImGui::GetWindowDrawList()->AddRect(corner, corner + size, ImGui::ColorConvertFloat4ToU32(ImVec4(FrameColor->r, FrameColor->g, FrameColor->b, 1.0f)),
					0.0f, ImDrawFlags_None, 0.2f * ImGui::GetFontSize());
			DrawOverlay(scene, corner);
			DrawList(scene, selection);
		}
		ImGui::End();
	}

	// ----- Handles (Chapter 71d) -----

	GizmoView ViewportPanel::GetGizmoView() const
	{
		return { m_Camera.GetCamera(m_Size.x / m_Size.y), m_Corner, m_Size };
	}

	void ViewportPanel::DrawTools(const std::vector<Command>& commands)
	{
		// The panel has no padding, and the picture begins right below the row
		const ImVec2 padding = 0.5f * ImGui::GetStyle().FramePadding;
		ImGui::SetCursorPos(ImGui::GetCursorPos() + padding);
		ImGui::PushStyleVarY(ImGuiStyleVar_ItemSpacing, padding.y);
		DrawToolbar(commands, "Tool");
		const bool isClicked = ImGui::Button(Editor::Icons::Options);
		ImGui::PopStyleVar();
		if (isClicked)
			ImGui::OpenPopup("Handles");
		ImGui::SetItemTooltip("Options, also in the preferences");
		if (ImGui::BeginPopup("Handles"))
		{
			VizEngine::FieldFile fields{ std::filesystem::path() };  // Only for the names, as in the hierarchy
			DescribeGizmoOptions(fields, Handles.Options);
			for (const VizEngine::ComponentField& field : fields.GetGroups()[0].Type.Fields)
			{
				ImGui::SetNextItemWidth(8.0f * ImGui::GetFontSize());
				VizEngine::DrawField(Engine::Get().GetUIManager(), field, field.Get(&Handles.Options));
			}
			ImGui::EndPopup();
		}
	}

	// Into the list of ImGui, over the picture. So nothing hides them, and they are sharp at each resolution
	void ViewportPanel::DrawHandles(const Theme& theme) const
	{
		const auto toColor = [](const glm::vec3& color, float opacity)
		{
			return ImGui::ColorConvertFloat4ToU32(ImVec4(color.r, color.g, color.b, opacity));
		};
		const std::vector<GizmoShape>& shapes = Handles.GetShapes();
		ImDrawList* list = ImGui::GetWindowDrawList();
		const ImVec2 corner(m_Corner.x, m_Corner.y), end(m_Corner.x + m_Size.x, m_Corner.y + m_Size.y);
		list->PushClipRect(corner, end, true);
		for (auto shape = shapes.rbegin(); shape != shapes.rend(); ++shape)
		{
			using Kind = GizmoHandle::Kind;
			const Kind kind = shape->Handle.What;
			const bool hasAxis = kind != Kind::MoveView && kind != Kind::TurnView && kind != Kind::ScaleAll;
			const bool isPointed = m_PointedHandle == shape->Handle;
			const glm::vec3 axes[] = { theme.AxisX, theme.AxisY, theme.AxisZ };
			const glm::vec3 color = isPointed ? theme.Pointed : hasAxis ? axes[shape->Handle.Axis] : glm::vec3(0.7f);
			float opacity = shape->Opacity;
			if (Handles.GetDragged() && !isPointed)
				opacity *= 0.25f;

			list->AddPolyline(reinterpret_cast<const ImVec2*>(shape->Line.data()), static_cast<int>(shape->Line.size()),
				toColor(color, opacity), ImDrawFlags_None, Handles.Options.Thickness);
			list->AddConvexPolyFilled(reinterpret_cast<const ImVec2*>(shape->Area.data()), static_cast<int>(shape->Area.size()),
				toColor(color, kind == Kind::MovePlane ? 0.5f * opacity : opacity));
		}

		if (Handles.GetDragged() && !Handles.GetNumbers().empty())
		{
			const std::vector<glm::vec2> trace = Handles.GetTrace();
			list->AddPolyline(reinterpret_cast<const ImVec2*>(trace.data()), static_cast<int>(trace.size()), IM_COL32(255, 255, 255, 180), ImDrawFlags_None, 1.0f);
			if (Handles.Options.ShowNumbers)
			{
				const std::string& text = Handles.GetNumbers();
				const ImVec2 padding = ImGui::GetStyle().FramePadding;
				const ImVec2 size = ImGui::CalcTextSize(text.c_str()) + 2.0f * padding;
				const float em = ImGui::GetFontSize();
				const ImVec2 place = ImClamp(ImGui::GetMousePos() + ImVec2(em, em), corner, ImMax(corner, end - size));
				list->AddRectFilled(place, place + size, IM_COL32(0, 0, 0, 170), 4.0f);
				list->AddText(place + padding, IM_COL32_WHITE, text.c_str());
			}
		}
		list->PopClipRect();
	}

	// Nobody should look for objects that are gone only because of a key (Chapter 71c)
	void ViewportPanel::DrawIsolation(const ImVec2& corner, const ImVec2& size, Visibility& visibility)
	{
		if (!visibility.IsIsolated()) return;
		const char* text = "Only the selection is visible. Show the rest";
		const float width = ImGui::CalcTextSize(text).x + 2.0f * ImGui::GetStyle().FramePadding.x;
		ImGui::SetCursorScreenPos(corner + ImVec2(0.5f * (size.x - width), size.y - 1.5f * ImGui::GetFrameHeight()));
		if (ImGui::Button(text))
			visibility.StopIsolating();
	}

	void ViewportPanel::DrawOverlay(const VizEngine::Scene& scene, const ImVec2& place) const
	{
		std::string text;
		if (Options.ShowOverlay)
		{
			const glm::vec3& camera = m_Camera.Place.Position;
			text = DescribePicture(*m_View, Options);  // Chapter 71g
			if (Options.ShowCamera) text += fmt::format("Camera {:.1f}, {:.1f}, {:.1f}\n", camera.x, camera.y, camera.z);
			if (Options.ShowSelection && !m_View->Selected.empty())
				text += fmt::format("{} selected, {} triangles\n", m_View->Selected.size(), FormatCount(CountTriangles(scene, m_View->Selected)));
		}
		if (m_IsFlying)
			text += fmt::format("{:.1f} m/s\n", m_Camera.GetSpeed());
		DrawPictureText(text, place);
	}

	// Chapter 71g
	std::string DescribePicture(const VizEngine::RenderView& view, const ViewportOptions& lines)
	{
		std::string text;
		const float rate = ImGui::GetIO().Framerate;
		if (lines.ShowFrameTime) text += fmt::format("Frame {:.1f} ms, {:.0f} per second\n", 1000.0f / rate, rate);
		if (lines.ShowGPUTime) text += fmt::format("GPU {:.2f} ms\n", view.Timer.GetTotalMilliseconds());
		if (lines.ShowSize) text += fmt::format("Picture {} x {}\n", view.Width, view.Height);
		// Chapter 71c
		if (lines.ShowDrawn) text += fmt::format("{} draw calls, {} triangles\n", FormatCount(view.Drawn.Calls), FormatCount(view.Drawn.Triangles));
		if (lines.ShowObjects) text += fmt::format("{} of {} objects\n", FormatCount(view.VisibleObjects.size()), FormatCount(Engine::Get().GetSceneRenderer().GetObjectCount()));
		return text;
	}

	void DrawPictureText(std::string text, const ImVec2& place)
	{
		if (text.empty()) return;
		text.pop_back();  // The last end of a line

		// At the corner of the picture, on a dark ground, because the scene can have any color
		const float padding = 0.5f * ImGui::GetFontSize();
		const ImVec2 corner = place + ImVec2(padding, padding);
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
			.Field("All Shapes", &ViewportOptions::ShowShapes).Help("Lines for all lights, cameras and components that can draw themselves. Otherwise only for what is selected")
			.Field("Overlay", &ViewportOptions::ShowOverlay).Help("Numbers in the corner of the viewport")
			.Field("Overlay: Frame Time", &ViewportOptions::ShowFrameTime)
			.Field("Overlay: GPU Time", &ViewportOptions::ShowGPUTime).Help("Of the picture of the scene, without the panels")
			.Field("Overlay: Size", &ViewportOptions::ShowSize).Help("Pixels of the picture")
			.Field("Overlay: Camera", &ViewportOptions::ShowCamera).Help("Its place in the scene")
			.Field("Overlay: Draw Calls", &ViewportOptions::ShowDrawn).Help("How often the graphics card gets an object to draw, and how many triangles they have. Without the shadow map")
			.Field("Overlay: Objects", &ViewportOptions::ShowObjects).Help("In the view of the camera, and in the whole scene")
			.Field("Overlay: Selection", &ViewportOptions::ShowSelection)
			.Field("Camera Preview", &ViewportOptions::ShowPreview).Help("What the selected camera sees, in the corner of the viewport")
			.Field("Preview Size", &ViewportOptions::PreviewSize, { 10.0f, 60.0f }).Help("Percent of the viewport");
		file.AddGroup("Selecting", Selecting)
			.Field("Parts at Once", &SelectingOptions::PartsAtOnce).Help("A click selects the part of a prefab copy. Otherwise the whole copy first, and the part with the next click")
			.Field("Highlight below the Mouse", &SelectingOptions::ShowPointed).Help("Show what a click would select")
			.Field("Outline Width", &SelectingOptions::OutlineWidth, { 1.0f, 8.0f }).Help("Pixels")
			.Field("Outline behind Objects", &SelectingOptions::HiddenOpacity, { 0.0f, 1.0f }).Help("How strong the outline is where something hides the object. 0: not visible")
			.Field("Reach", &SelectingOptions::Reach, { 0.0f, 20.0f }).Help("Pixels. A click finds thin objects at this distance too");
		file.AddGroup("Icons", Icons)
			.Field("Show", &IconOptions::Show).Help("Icons for what has no mesh. A click selects it")
			.Field("Lights", &IconOptions::Lights)
			.Field("Cameras", &IconOptions::Cameras)
			.Field("Sun and Sky", &IconOptions::Sky).Help("If they have a Transform. Otherwise they have no place")
			.Field("Components of the Game", &IconOptions::Game).Help("Those that bring an icon")
			.Field("Size", &IconOptions::Size, { 12.0f, 96.0f }).Help("Pixels")
			.Field("Behind Objects", &IconOptions::HiddenOpacity, { 0.0f, 1.0f }).Help("How strong an icon is where something hides it. 0: not visible");
		file.AddGroup("Grid", Grid)
			.Field("Show", &GridOptions::Show)
			.Field("Step", &GridOptions::Step, { 0.1f, 10.0f }).Help("Meters between two lines. From far away, only the stronger ones stay")
			.Field("Lines per Step", &GridOptions::LinesPerStep, { 2.0f, 16.0f }).Help("After so many lines, there is a stronger one")
			.Field("Height", &GridOptions::Height, { -10.0f, 10.0f })
			.Field("Opacity", &GridOptions::Opacity, { 0.05f, 1.0f })
			.Field("Distance", &GridOptions::Distance, { 10.0f, 1000.0f }).Help("Meters from the camera to the end of the grid");
		DescribeGizmoOptions(file, Handles.Options);  // Chapter 71d
	}
}
