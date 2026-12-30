// VizEngine/src/VizEngine/Core/ProjectSettings.cpp

#include "ProjectSettings.h"
#include "Settings.h"

#include "json.hpp"  // Comes with tinygltf

#include <algorithm>
#include <iterator>

using json = nlohmann::ordered_json;  // Keeps the order of the entries

namespace VizEngine
{
	static const char* const s_ModeNames[] = { "window", "maximized", "fullscreen" };  // In the order of the enum

	// The name of a project becomes the name of a folder
	bool IsFolderName(const std::string& name)
	{
		if (name.empty() || name.find_first_of("/\\:*?\"<>|") != std::string::npos)
			return false;

		// Also refuses "." and "..", which are other folders
		const auto isBad = [](char c) { return c == '.' || c == ' '; };
		return !isBad(name.front()) && !isBad(name.back());
	}

	// =========================================================================
	// Reading. There is no log yet when a program reads its project, so a wrong entry is only skipped
	// =========================================================================
	static void Read(const json& object, const char* key, std::string& value)
	{
		const auto entry = object.find(key);
		if (entry != object.end() && entry->is_string()) value = entry->get<std::string>();
	}

	static void Read(const json& object, const char* key, bool& value)
	{
		const auto entry = object.find(key);
		if (entry != object.end() && entry->is_boolean()) value = entry->get<bool>();
	}

	static void Read(const json& object, const char* key, int& value)
	{
		const auto entry = object.find(key);
		if (entry != object.end() && entry->is_number_integer())
			value = static_cast<int>(std::clamp<double>(entry->get<double>(), WindowSettings::MinSize, WindowSettings::MaxSize));
	}

	std::string ReadProject(const std::string& text, ProjectSettings& project)
	{
		project = {};
		const json root = json::parse(text, nullptr, false);  // false: no exception, the result is not an object
		if (!root.is_object()) return "It is not a valid JSON object";

		Read(root, "name", project.Name);
		Read(root, "engine", project.Engine);  // Chapter 73e
		Read(root, "assets", project.Assets);
		Read(root, "startScene", project.StartScene);
		Read(root, "icon", project.Icon);
		Read(root, "userFolder", project.UserFolder);
		if (!IsFolderName(project.UserFolder)) project.UserFolder.clear();

		if (const auto window = root.find("window"); window != root.end() && window->is_object())
		{
			Read(*window, "title", project.Window.Title);
			Read(*window, "width", project.Window.Width);
			Read(*window, "height", project.Window.Height);
			Read(*window, "resizable", project.Window.Resizable);
			Read(*window, "vsync", project.Window.VSync);
			const auto mode = std::find(std::begin(s_ModeNames), std::end(s_ModeNames), window->value("mode", json()));
			if (mode != std::end(s_ModeNames)) project.Window.Mode = static_cast<int>(mode - std::begin(s_ModeNames));
		}
		return IsFolderName(project.Name) ? "" : "\"" + project.Name + "\" cannot be the name of a project";
	}

	// =========================================================================
	// Writing
	// =========================================================================
	template <typename Value>
	static void Write(json& object, const char* key, const Value& value, const Value& usual)
	{
		if (value == usual) object.erase(key);
		else object[key] = value;
	}

	std::string WriteProject(const std::string& text, const ProjectSettings& project)
	{
		json root = json::parse(text, nullptr, false);
		if (!root.is_object()) root = json::object();
		const ProjectSettings usual;

		root["name"] = project.Name;
		Write(root, "engine", project.Engine, usual.Engine);  // Chapter 73e
		root["assets"] = project.Assets;
		Write(root, "startScene", project.StartScene, usual.StartScene);
		Write(root, "icon", project.Icon, usual.Icon);
		Write(root, "userFolder", project.UserFolder, usual.UserFolder);

		json window = root.contains("window") && root["window"].is_object() ? root["window"] : json::object();
		Write(window, "title", project.Window.Title, usual.Window.Title);
		Write(window, "width", project.Window.Width, usual.Window.Width);
		Write(window, "height", project.Window.Height, usual.Window.Height);
		Write(window, "resizable", project.Window.Resizable, usual.Window.Resizable);
		Write(window, "vsync", project.Window.VSync, usual.Window.VSync);
		Write<std::string>(window, "mode", s_ModeNames[std::clamp(project.Window.Mode, 0, 2)], s_ModeNames[usual.Window.Mode]);
		if (window.empty()) root.erase("window");
		else root["window"] = window;

		return root.dump(2) + "\n";
	}
}
