// Editor/src/Core/ProjectTemplates.cpp

#include "ProjectTemplates.h"
#include "FileChanges.h"
#include "ProjectList.h"
#include "ProjectVersion.h"

#include <VizEngine/Core/Paths.h>

#include <algorithm>
#include <fstream>
#include <iterator>
#include <system_error>

namespace fs = std::filesystem;

namespace Editor
{
	using VizEngine::Paths;

	static constexpr const char* s_About = "template.txt";

	static std::string ReadText(const fs::path& file)
	{
		std::ifstream stream(file, std::ios::binary);
		return std::string(std::istreambuf_iterator<char>(stream), {});
	}

	std::vector<ProjectTemplate> ListTemplates(const std::vector<fs::path>& folders)
	{
		std::vector<ProjectTemplate> templates;
		for (const fs::path& folder : folders)
		{
			const auto first = static_cast<std::ptrdiff_t>(templates.size());
			std::error_code error;
			for (fs::directory_iterator i(folder, error), end; !error && i != end; i.increment(error))
			{
				std::string about = ReadText(i->path() / s_About);
				while (about.ends_with('\n') || about.ends_with('\r')) about.pop_back();
				if (!about.empty()) templates.push_back({ Paths::ToUtf8(i->path().filename()), about, i->path() });
			}
			std::sort(templates.begin() + first, templates.end(), [](const ProjectTemplate& a, const ProjectTemplate& b) { return a.Name < b.Name; });
		}
		return templates;
	}

	std::string GetCodeName(const std::string& name)
	{
		std::string code;
		for (const char c : name)
			if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) code += c;
		return code.empty() || (code[0] >= '0' && code[0] <= '9') ? "Game" + code : code;
	}

	std::string CheckNewProject(const std::string& name, const fs::path& folder)
	{
		if (const std::string fault = CheckFileName(name); !fault.empty()) return fault;
		std::error_code error;
		if (!folder.is_absolute()) return "The place needs a complete path";
		if (fs::exists(folder, error) && !fs::is_directory(folder, error)) return "There is a file with this name";
		if (fs::exists(folder, error) && !fs::is_empty(folder, error)) return "This folder has files already";
		return "";
	}

	static void Fill(std::string& text, const std::string& from, const std::string& to)
	{
		for (size_t place = text.find(from); place != std::string::npos; place = text.find(from, place + to.size()))
			text.replace(place, from.size(), to);
	}

	std::string MakeProject(const ProjectTemplate& source, const std::string& name, const fs::path& folder)
	{
		if (const std::string fault = CheckNewProject(name, folder); !fault.empty()) return fault;
		const auto fill = [&](std::string text)
		{
			Fill(text, "@NAME@", name);
			Fill(text, "@CODE@", GetCodeName(name));
			return text;
		};

		std::error_code error;
		const bool wasThere = fs::exists(folder, error);
		std::string fault;
		try
		{
			fs::create_directories(folder);
			for (const fs::directory_entry& entry : fs::recursive_directory_iterator(source.Folder))
			{
				const std::string path = fill(Paths::ToUtf8(fs::relative(entry.path(), source.Folder)));
				const fs::path target = folder / fs::path(std::u8string(path.begin(), path.end()));
				if (path == s_About) continue;
				if (entry.is_directory())
				{
					fs::create_directories(target);
					continue;
				}
				// A picture can contain any bytes, and also one that is 0
				const std::string text = ReadText(entry.path());
				std::ofstream stream(target, std::ios::binary);
				stream << (text.find('\0') == std::string::npos ? fill(text) : text);
				if (!stream.flush()) fault = Paths::ToUtf8(target) + " cannot be written";
			}
		}
		catch (const fs::filesystem_error& failure) { fault = failure.what(); }
		// Also a template of the user, who may have made it with an older engine (Chapter 73e)
		if (const std::string file = FindProjectFile(folder); fault.empty() && !file.empty()) fault = UpdateProject(Paths::Resolve(file));
		if (fault.empty()) return "";

		// Everything in there is from us. The folder was empty, see CheckNewProject()
		for (fs::directory_iterator i(folder, error), end; !error && i != end; i.increment(error))
		{
			std::error_code ignored;
			fs::remove_all(i->path(), ignored);
		}
		if (!wasThere) fs::remove(folder, error);
		return fault;
	}
}
