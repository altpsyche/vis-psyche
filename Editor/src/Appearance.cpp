// Editor/src/Appearance.cpp

#include "Appearance.h"

#include <VizEngine/Core/Paths.h>
#include <VizEngine/Engine.h>
#include <VizEngine/GUI/Inspector.h>
#include <VizEngine/GUI/UIManager.h>
#include <VizEngine/Log.h>

#include <imgui.h>

namespace fs = std::filesystem;

namespace Editor
{
	using VizEngine::Paths;

	Appearance::Appearance()
		: m_Files(NamedFiles::GetUserFolder("themes"), ".theme.json", Paths::Resolve("resources/editor/themes"))
	{
	}

	// =========================================================================
	// Fonts
	// =========================================================================

	static ImFont* AddFont(const char* name, bool merge = false)
	{
		const fs::path file = Paths::Resolve(std::string("resources/editor/fonts/") + name);
		std::error_code error;
		if (!fs::is_regular_file(file, error))
		{
			VP_WARN("There is no font {}", Paths::ToUtf8(file));
			return nullptr;
		}
		ImFontConfig config;
		config.MergeMode = merge;
		return ImGui::GetIO().Fonts->AddFontFromFileTTF(Paths::ToUtf8(file).c_str(), 0.0f, &config);
	}

	void Appearance::LoadFonts()
	{
		// The first font is the one that everything uses
		if (!AddFont("Roboto-Medium.ttf"))
			ImGui::GetIO().Fonts->AddFontDefault();
		AddFont("FontAwesome6-Solid.ttf", true);  // Icons are letters too, see Icons.h (Chapter 69)

		// Cousine has only Latin letters. What it does not have comes from Roboto
		m_CodeFont = AddFont("Cousine-Regular.ttf");
		if (m_CodeFont)
			AddFont("Roboto-Medium.ttf", true);
	}

	// =========================================================================
	// Theme and Style
	// =========================================================================

	void Appearance::DescribeOptions(VizEngine::FieldFile& file)
	{
		file.AddGroup("Appearance", Options)
			.Field("Font Size", &AppearanceOptions::FontSize, { 10.0f, 30.0f })
			.Field("Scale", &AppearanceOptions::Scale, { 0.5f, 3.0f }).Help("Of the whole interface. The scale of the display is already in it")
			.Field("Corners", &AppearanceOptions::Corners, { 0.0f, 12.0f }).Help("0: not round")
			.Field("Spacing", &AppearanceOptions::Spacing, { 0.5f, 2.0f })
			.Field("Borders", &AppearanceOptions::Borders).Help("Around fields and buttons")
			.Field("Own Accent", &AppearanceOptions::OwnAccent).Help("Use the color below in each theme, instead of the one of the theme")
			.Color("Accent", &AppearanceOptions::Accent)
			.Hidden("Theme", &AppearanceOptions::Theme);  // DrawTheme() has a list for it
	}

	Theme Appearance::GetTheme() const
	{
		Theme theme = m_Theme;
		if (Options.OwnAccent)
			theme.Accent = Options.Accent;
		return theme;
	}

	void Appearance::Update()
	{
		if (m_Theme != m_Saved && !ImGui::IsAnyItemActive())
		{
			WriteTheme(m_File, m_Theme);
			m_Saved = m_Theme;
		}

		const double now = ImGui::GetTime();
		bool isNew = Options.Theme != m_Loaded;
		if (now >= m_NextLook)
		{
			m_NextLook = now + 0.25;
			isNew |= m_Watch.HasChanged();
		}
		if (isNew)
			LoadTheme();
	}

	void Appearance::LoadTheme()
	{
		m_Names = m_Files.List();
		m_Loaded = Options.Theme;
		m_File = m_Files.Find(m_Loaded);
		m_CanChange = false;
		m_Watch = {};
		if (m_File.empty())
		{
			VP_WARN("There is no theme \"{}\". The editor uses the colors of \"dark\"", m_Loaded);
			m_Theme = m_Saved = {};
			return;
		}

		m_Watch.Add(m_File);
		if (ReadTheme(m_File, m_Theme))
			m_CanChange = !m_Files.IsSupplied(m_Loaded);
		else
			VP_WARN("{} is not a valid JSON object. The colors stay as they are until it is one", Paths::ToUtf8(m_File));
		m_Saved = m_Theme;
	}

	void Appearance::ApplyStyle()
	{
		// A slider for the size would move away under the mouse, so sizes wait until it is let go
		if (!ImGui::IsAnyItemActive())
			m_Sizes = Options;
		const float displayScale = ImGui::GetMainViewport()->DpiScale;  // 0 before the first frame
		ImGui::GetStyle() = MakeStyle(GetTheme(), m_Sizes, displayScale > 0.0f ? displayScale : 1.0f);
	}

	// =========================================================================
	// Preferences
	// =========================================================================

	void Appearance::DrawTheme()
	{
		ImGui::SeparatorText("Theme");
		ImGui::SetNextItemWidth(14.0f * ImGui::GetFontSize());
		if (ImGui::BeginCombo("##Theme", Options.Theme.c_str()))
		{
			if (ImGui::IsWindowAppearing())
				m_Names = m_Files.List();
			for (const std::string& name : m_Names)
			{
				if (ImGui::Selectable(name.c_str(), name == Options.Theme))
					Options.Theme = name;
			}
			ImGui::EndCombo();
		}

		ImGui::SameLine();
		if (ImGui::Button("Copy..."))
			m_CopyPopup.Open("my " + Options.Theme);
		if (m_CopyPopup.Draw(m_Files))
		{
			WriteTheme(m_Files.GetFile(m_CopyPopup.GetName()), m_Theme);
			Options.Theme = m_CopyPopup.GetName();
		}

		ImGui::SameLine();
		ImGui::BeginDisabled(!m_CanChange);
		if (ImGui::Button("Delete"))
			ImGui::OpenPopup("Delete Theme");
		ImGui::EndDisabled();
		if (ImGui::BeginPopup("Delete Theme"))
		{
			if (ImGui::MenuItem(("Delete \"" + m_Loaded + "\" for good").c_str()) && m_Files.Delete(m_Loaded))
				Options.Theme = AppearanceOptions().Theme;
			ImGui::EndPopup();
		}

		if (!m_CanChange)
			ImGui::TextDisabled("Make a copy to change the colors");
		if (GetContrast(m_Theme.Text, m_Theme.Panel) < 4.5f)
			ImGui::TextUnformatted("Text and panel are too similar to read well");

		ImGui::BeginDisabled(!m_CanChange);
		VizEngine::FieldFile fields{ fs::path() };  // Only for the names
		DescribeTheme(fields, m_Theme);
		for (const VizEngine::ComponentField& field : fields.GetGroups()[0].Type.Fields)
		{
			ImGui::SetNextItemWidth(14.0f * ImGui::GetFontSize());
			VizEngine::DrawField(VizEngine::Engine::Get().GetUIManager(), field, field.Get(&m_Theme));
		}
		ImGui::EndDisabled();
	}
}
