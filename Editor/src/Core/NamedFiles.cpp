// Editor/src/Core/NamedFiles.cpp

#include "NamedFiles.h"

#include <VizEngine/Core/Paths.h>

#include <algorithm>
#include <cctype>

namespace fs = std::filesystem;

namespace Editor
{
	fs::path NamedFiles::GetUserFolder(const std::string& name)
	{
		const fs::path file = VizEngine::Paths::GetUserFile(".log");
		return file.empty() ? fs::path() : file.parent_path() / name;
	}

	static constexpr size_t s_MaxLength = 40;

	// Two names that differ only here are the same file on Windows
	static std::string ToLower(std::string text)
	{
		for (char& c : text)
			c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
		return text;
	}

	bool IsDeviceName(const std::string& name)
	{
		const std::string lower = ToLower(name);
		const bool hasNumber = lower.size() == 4 && (lower.starts_with("com") || lower.starts_with("lpt")) && lower[3] >= '1' && lower[3] <= '9';
		return hasNumber || lower == "con" || lower == "prn" || lower == "aux" || lower == "nul";
	}

	// The same rules on all systems, because people give their themes to others
	std::string NamedFiles::CheckName(const std::string& name)
	{
		if (name.empty()) return "Give it a name";
		if (name.size() > s_MaxLength) return "The name is too long";
		const auto isGood = [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ' || c == '-' || c == '_'; };
		if (!std::all_of(name.begin(), name.end(), isGood)) return "Only letters from A to Z, digits, spaces, - and _";
		if (name.front() == ' ' || name.back() == ' ') return "No space at the beginning or the end";
		if (IsDeviceName(name)) return "Windows does not allow this name";
		return "";
	}

	std::vector<std::string> NamedFiles::ListFolder(const fs::path& folder) const
	{
		std::vector<std::string> names;
		std::error_code error;  // No folder is an empty list
		for (fs::directory_iterator i(folder, error), end; !error && i != end; i.increment(error))
		{
			std::string name = VizEngine::Paths::ToUtf8(i->path().filename());
			if (!name.ends_with(m_Ending)) continue;
			name.resize(name.size() - m_Ending.size());
			if (CheckName(name).empty())
				names.push_back(name);
		}
		std::sort(names.begin(), names.end(), [](const std::string& a, const std::string& b) { return ToLower(a) < ToLower(b); });
		return names;
	}

	std::vector<std::string> NamedFiles::List() const
	{
		std::vector<std::string> names = ListFolder(m_Supplied);
		for (const std::string& name : ListFolder(m_Folder))
		{
			if (!IsSupplied(name))
				names.push_back(name);
		}
		return names;
	}

	bool NamedFiles::IsSupplied(const std::string& name) const
	{
		for (const std::string& supplied : ListFolder(m_Supplied))
		{
			if (ToLower(supplied) == ToLower(name)) return true;
		}
		return false;
	}

	fs::path NamedFiles::Find(const std::string& name) const
	{
		if (!CheckName(name).empty()) return {};  // Somebody may have written "../x" into the preferences
		std::error_code error;
		for (const fs::path& folder : { m_Supplied, m_Folder })
		{
			const fs::path file = folder / (name + m_Ending);
			if (!folder.empty() && fs::is_regular_file(file, error)) return file;
		}
		return {};
	}

	std::string NamedFiles::Check(const std::string& name) const
	{
		if (m_Folder.empty()) return "There is no folder for your files. The log says why";
		if (const std::string fault = CheckName(name); !fault.empty()) return fault;
		for (const std::string& other : List())
		{
			if (ToLower(other) == ToLower(name)) return "There is one with this name";
		}
		return "";
	}

	bool NamedFiles::Delete(const std::string& name) const
	{
		if (IsSupplied(name)) return false;
		const fs::path file = Find(name);
		std::error_code error;
		return !file.empty() && fs::remove(file, error);
	}
}
