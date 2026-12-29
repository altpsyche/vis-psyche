// Editor/src/Panels/StatisticsPanel.cpp

#include "StatisticsPanel.h"
#include "Core/SceneStatistics.h"
#include "Core/Visibility.h"

#include <VizEngine/Engine.h>
#include <VizEngine/Renderer/SceneRenderer.h>

#include <imgui.h>

#include <spdlog/fmt/fmt.h>

#include <algorithm>
#include <string>

namespace Editor
{
	using Times = std::vector<VizEngine::TimeAverages::Time>;

	// A name on the left and a number on the right, so that the digits are below each other
	static void DrawRow(const char* name, const std::string& value)
	{
		ImGui::TableNextRow();
		ImGui::TableNextColumn();
		ImGui::TextUnformatted(name);
		ImGui::TableNextColumn();
		ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - ImGui::CalcTextSize(value.c_str()).x);
		ImGui::TextUnformatted(value.c_str());
	}

	static void DrawTime(const char* name, double milliseconds)
	{
		DrawRow(name, fmt::format("{:.3f} ms", milliseconds));
	}

	static bool StartSection(const char* name)
	{
		return ImGui::CollapsingHeader(name, ImGuiTreeNodeFlags_DefaultOpen)
			// In a wide panel, the number would be far away from its name
			&& ImGui::BeginTable(name, 2, ImGuiTableFlags_RowBg, ImVec2(std::min(ImGui::GetContentRegionAvail().x, 28.0f * ImGui::GetFontSize()), 0.0f));
	}

	void StatisticsPanel::Draw(bool& isOpen, const VizEngine::Scene& scene, const VizEngine::RenderView* view, const Visibility& visibility,
		const std::vector<entt::entity>& selected)
	{
		if (!isOpen) return;
		if (!ImGui::Begin(Name, &isOpen))
		{
			ImGui::End();
			return;
		}
		VizEngine::Engine& engine = VizEngine::Engine::Get();
		VizEngine::SceneRenderer& renderer = engine.GetSceneRenderer();

		if (!view)
			ImGui::TextDisabled("The viewport is not visible");
		else
		{
			if (StartSection("Picture"))
			{
				DrawRow("Size", fmt::format("{} x {}", view->Width, view->Height));
				DrawRow("Objects in view", FormatCount(view->VisibleObjects.size() + view->VisibleInstances.size()));
				DrawRow("Draw calls", FormatCount(view->Drawn.Calls));
				DrawRow("Triangles", FormatCount(view->Drawn.Triangles));
				DrawRow("Objects in the shadow map", FormatCount(renderer.GetShadowCasterCount()));
				DrawRow("Draw calls for shadows", FormatCount(renderer.GetShadowDrawn().Calls));
				DrawRow("Triangles for shadows", FormatCount(renderer.GetShadowDrawn().Triangles));
				ImGui::EndTable();
			}
			if (StartSection("GPU"))
			{
				// What all views share comes first, as in the frame (Chapter 67)
				for (const Times* times : { &renderer.GetTimer()->GetTimes(), &view->Timer.GetTimes() })
					for (const auto& time : *times)
						DrawTime(time.Name.c_str(), time.Milliseconds);
				DrawTime("Total", renderer.GetTimer()->GetTotalMilliseconds() + view->Timer.GetTotalMilliseconds());
				ImGui::EndTable();
			}
		}
		if (StartSection("CPU"))
		{
			for (const auto& time : engine.GetCPUTimer().GetTimes())
				DrawTime(time.Name.c_str(), time.Milliseconds);
			DrawTime("Total", engine.GetCPUTimer().GetTotalMilliseconds());
			ImGui::EndTable();
		}
		if (StartSection("Scene"))
		{
			const SceneStatistics statistics = CountScene(scene);
			DrawRow("Entities", FormatCount(statistics.Entities));
			DrawRow("Objects", FormatCount(statistics.Objects));
			if (statistics.Copies > 0)
				DrawRow("Copies of instanced objects", FormatCount(statistics.Copies));
			DrawRow("Lights", FormatCount(statistics.Lights));
			DrawRow("Cameras", FormatCount(statistics.Cameras));
			DrawRow("Switched off", FormatCount(statistics.Off));
			DrawRow("Hidden", FormatCount(visibility.GetEntities(Mark::Hidden).size()));
			DrawRow("Locked", FormatCount(visibility.GetEntities(Mark::Locked).size()));
			DrawRow("Selected", FormatCount(selected.size()));
			DrawRow("Triangles of the selection", FormatCount(CountTriangles(scene, selected)));
			ImGui::EndTable();
		}
		ImGui::End();
	}
}
