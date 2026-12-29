// Editor/src/Panels/AssetPicture.cpp

#define IMGUI_DEFINE_MATH_OPERATORS  // For + with ImVec2
#include "AssetPicture.h"
#include "AssetDrag.h"

#include <VizEngine/OpenGL/Texture.h>

#include <imgui.h>
#include <imgui_internal.h>  // Calculating with ImVec2

#include <algorithm>
#include <cfloat>

namespace Editor
{
	static ImVec2 GetPixels(const VizEngine::Texture& picture)
	{
		return ImVec2(static_cast<float>(picture.GetWidth()), static_cast<float>(picture.GetHeight()));
	}

	void DrawPicture(const VizEngine::Texture& picture, const ImVec2& corner, const ImVec2& size)
	{
		const ImVec2 pixels = GetPixels(picture);
		const ImVec2 area = pixels * std::min(size.x / pixels.x, size.y / pixels.y);
		const ImVec2 place = corner + 0.5f * (size - area);
		// OpenGL has the lowest row first
		ImGui::GetWindowDrawList()->AddImageRounded(static_cast<ImTextureID>(picture.GetID()), place, place + area, ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f),
			IM_COL32_WHITE, ImGui::GetStyle().FrameRounding);
	}

	void DrawAsset(const VizEngine::Texture* picture, AssetKind kind, float size)
	{
		const ImVec2 corner = ImGui::GetCursorScreenPos(), area(size, size);
		ImGui::Dummy(area);
		if (picture)
		{
			DrawPicture(*picture, corner, area);
			return;
		}
		const char* icon = GetIcon(kind);
		const float letter = std::min(ImGui::GetFontSize(), 0.7f * size);
		const ImVec2 text = ImGui::GetFont()->CalcTextSizeA(letter, FLT_MAX, 0.0f, icon);
		ImGui::GetWindowDrawList()->AddText(ImGui::GetFont(), letter, corner + 0.5f * (area - text), ImGui::GetColorU32(ImGuiCol_TextDisabled), icon);
	}

	void DrawLargePicture(const VizEngine::Texture& picture, float side)
	{
		const ImVec2 pixels = GetPixels(picture);
		ImGui::Image(static_cast<ImTextureID>(picture.GetID()), pixels * (side / std::max(pixels.x, pixels.y)), ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
	}
}
