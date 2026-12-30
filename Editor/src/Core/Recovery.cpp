// Editor/src/Core/Recovery.cpp

#include "Recovery.h"
#include "NamedFiles.h"

#include <VizEngine/Core/Paths.h>

#include <chrono>
#include <cstdio>

namespace fs = std::filesystem;

namespace Editor
{
	using VizEngine::Paths;

	fs::path Recovery::GetProjectFile()
	{
		const fs::path folder = NamedFiles::GetUserFolder("recovery");
		if (folder.empty()) return {};

		// Two copies of a project have the same name. Mixing them up would write the scene of one over that of the other
		const entt::id_type hash = entt::hashed_string::value(Paths::ToUtf8(Paths::Resolve("assets")).c_str());
		char ending[24];
		std::snprintf(ending, sizeof(ending), "-%08x.json", static_cast<unsigned int>(hash));
		return folder / (Paths::GetProjectName() + ending);
	}

	void Recovery::Describe(VizEngine::FieldFile& file)
	{
		file.AddGroup("Recovery", *this)
			.Field("Scene", &Recovery::m_Path)
			.Field("Text", &Recovery::m_Text)
			.Field("Materials", &Recovery::m_Materials);
	}

	bool Recovery::Find()
	{
		VizEngine::FieldFile file(m_File);
		Describe(file);
		m_IsOurs = file.Read() && !m_Text.empty();
		return m_IsOurs;
	}

	void Recovery::Write(const SceneDocument& document)
	{
		if (!Options.Enabled || !document.IsChanged()) return;
		if (m_IsOurs && document.GetText() == m_Text && document.GetMaterialText() == m_Materials) return;

		m_Path = document.GetPath();
		m_Text = document.GetText();
		m_Materials = document.GetMaterialText();
		m_IsOurs = true;
		VizEngine::FieldFile file(m_File);
		Describe(file);
		file.Save();  // First into a second file, so a crash in this moment leaves the old one (Chapter 57)
	}

	void Recovery::Update(double now, const SceneDocument& document)
	{
		if (!Options.Enabled || !document.IsChanged())
		{
			Clear();
			m_Next = now;
		}
		else if (now >= m_Next)
		{
			Write(document);
			m_Next = now + Options.Seconds;
		}
	}

	void Recovery::MoveTo(const fs::path& file)
	{
		std::error_code ignored;
		if (m_IsOurs)
			fs::rename(m_File, file, ignored);
		m_File = file;
	}

	void Recovery::Clear()
	{
		std::error_code ignored;
		if (m_IsOurs)
			fs::remove(m_File, ignored);
		m_IsOurs = false;
	}

	std::string Recovery::GetAge() const
	{
		std::error_code error;
		const auto written = fs::last_write_time(m_File, error);
		if (error) return "before";
		return WriteAge(std::chrono::duration_cast<std::chrono::seconds>(fs::file_time_type::clock::now() - written).count());
	}

	bool Recovery::IsSceneNewer() const
	{
		if (m_Path.empty()) return false;
		std::error_code error, sceneError;
		const auto written = fs::last_write_time(m_File, error);
		const auto scene = fs::last_write_time(Paths::Resolve(m_Path), sceneError);
		return !error && !sceneError && scene > written;
	}

	void Recovery::DescribeOptions(VizEngine::FieldFile& file)
	{
		file.AddGroup("Recovery", Options)
			.Field("Keep a Copy", &RecoveryOptions::Enabled).Help("Of what is not saved, in your user folder. After a crash, the editor asks whether you want it back")
			.Field("Seconds", &RecoveryOptions::Seconds, { 1.0f, 600.0f }).Help("Between two copies. After a crash, you lose at most so much");
	}

	std::string WriteAge(long long seconds)
	{
		const auto write = [](long long count, const char* unit) { return std::to_string(count) + " " + unit + (count == 1 ? " ago" : "s ago"); };
		if (seconds < 60) return "just now";
		if (seconds < 3600) return write(seconds / 60, "minute");
		if (seconds < 86400) return write(seconds / 3600, "hour");
		return write(seconds / 86400, "day");
	}
}
