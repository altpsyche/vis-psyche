// Editor/src/Core/GameExport.cpp

#include "GameExport.h"
#include "FileChanges.h"
#include "ProgramFile.h"

#include <VizEngine/Core/PackFile.h>
#include <VizEngine/Core/Paths.h>
#include <VizEngine/Core/ProjectSettings.h>

#include <algorithm>
#include <chrono>
#include <fstream>
#include <iterator>
#include <sstream>
#include <stdexcept>
#include <thread>
#include <utility>

namespace fs = std::filesystem;

namespace Editor
{
	using VizEngine::Paths;

	static constexpr const char* s_Names[] = { "Release", "Test", "Debug" };
	static constexpr int s_BuildTypes[] = { 1, 2, 0 };  // In the list of BuildOptions::Type

#ifdef _WIN32
	static constexpr const char* s_ProgramEnding = ".exe";
	static constexpr const char* s_Player = "Player.exe";
	static constexpr const char* s_Engine = "VizEngine.dll";
#else
	static constexpr const char* s_ProgramEnding = "";
	static constexpr const char* s_Player = "Player";
	static constexpr const char* s_Engine = "libVizEngine.so";
#endif

	static fs::path ToPath(const std::string& text) { return fs::path(std::u8string(text.begin(), text.end())); }

	static std::string ReadText(const fs::path& file)
	{
		std::ifstream stream(file, std::ios::binary);
		return std::string(std::istreambuf_iterator<char>(stream), {});
	}

	const char* GetExportName(int kind) { return s_Names[std::clamp(kind, 0, 2)]; }

	fs::path GetExportFolder(const ExportOptions& options)
	{
		const fs::path project = Paths::GetProjectFile().parent_path();
		return (project / (options.Folder.empty() ? ToPath("build/export") / GetExportName(options.Kind) : ToPath(options.Folder))).lexically_normal();
	}

	// ----- What may be replaced -----

	// Next to the program, with the entry "export" that no other paths file has
	static bool IsExport(const fs::path& folder)
	{
		std::error_code error;
		for (const auto& entry : fs::directory_iterator(folder, error))
			if (Paths::ToUtf8(entry.path().filename()).ends_with(".paths.json") && ReadText(entry.path()).find("\"export\"") != std::string::npos) return true;
		return false;
	}

	std::string CheckExportFolder(const fs::path& folder)
	{
		std::error_code error;
		if (!fs::exists(folder, error)) return "";
		if (!fs::is_directory(folder, error)) return Paths::ToUtf8(folder) + " is a file";
		if (fs::is_empty(folder, error) || IsExport(folder)) return "";
		return Paths::ToUtf8(folder) + " has other files in it, and an export would delete them";
	}

	std::string GameExport::CheckProject() const
	{
		if (Paths::GetProjectFile().empty()) return "No project is open";
		if (m_Package.empty()) return "There is no lib/cmake/VizPsyche next to the folder of the editor";
		if (!HasGameCode(Paths::GetProjectFile().parent_path())) return "The CMakeLists.txt of this project makes no game with find_package(VizPsyche) and vizpsyche_add_game()";
		const std::string program = ReadExportSettings().GetProgram();
		if (const std::string fault = CheckFileName(program); !fault.empty()) return fault;
		if (program == "assets" || program == "engine") return "The program cannot have the name of the folder " + program;
		return "";
	}

	// ----- Copying, in a thread of its own -----

	struct GameExport::Job
	{
		ExportOptions Options;
		std::string Program;
		fs::path Target;   // The folder of the game
		fs::path Library;  // The code of the game
		fs::path Player;
		fs::path Engine;
		fs::path Resources;
		VizEngine::ProjectSettings Project;
		std::vector<std::string> Always;
		std::atomic<bool>* IsStopped = nullptr;
		std::atomic<float>* Progress = nullptr;

		ExportResult Run() const;
		void Fill(const fs::path& folder, ExportResult& result) const;
		void CopyRuntime(const fs::path& folder, ExportResult& result) const;  // Chapter 73e
		void Finish(const fs::path& folder, ExportResult& result) const;
	};

	// The exceptions of std::filesystem name the file and what went wrong
	static void Copy(const fs::path& from, const fs::path& to)
	{
		fs::create_directories(to.parent_path());
		fs::copy_file(from, to);
		fs::permissions(to, fs::perms::owner_write, fs::perm_options::add);  // Or the next export could not delete it
	}

	static void Write(const fs::path& file, const std::string& text)
	{
		if (!WriteText(file, text)) throw std::runtime_error(Paths::ToUtf8(file) + " cannot be written");
	}

#ifdef _MSC_VER
	// The build of the game has written down where the files are. They go next to the program, where Windows looks first
	void GameExport::Job::CopyRuntime(const fs::path& folder, ExportResult& result) const
	{
	#ifdef _DEBUG
		result.Warnings.push_back("This engine was built as Debug, and Microsoft does not allow to pass on what it needs. The game only runs where Visual Studio is installed");
	#else
		std::istringstream lines(ReadText(fs::path(Library) += ".runtime.txt"));
		bool hasRuntime = false;
		for (std::string line; std::getline(lines, line);)
		{
			while (line.ends_with('\r')) line.pop_back();
			const fs::path file = ToPath(line);
			if (line.empty() || !fs::exists(file)) continue;
			Copy(file, folder / file.filename());
			hasRuntime = true;
		}
		if (!hasRuntime)
			result.Warnings.push_back("The runtime of Visual C++ was not found. Players who do not have it need https://aka.ms/vs/17/release/vc_redist.x64.exe");
	#endif
	}
#endif

	void GameExport::Job::Fill(const fs::path& folder, ExportResult& result) const
	{
		// The program, under the name of the game
		result.Program = folder / ToPath(Program + s_ProgramEnding);
		Copy(Player, result.Program);
		Copy(Engine, folder / Engine.filename());
		Copy(Library, folder / Library.filename());

		// Only what players need, and only names without a folder of this computer
		const std::string place = Options.Pack ? Program + ".pack/" : "";  // A pack is like a folder (Chapter 73d)
		Write(fs::path(result.Program).replace_extension(".paths.json"), "{\n  \"engine\": \"" + place + "engine\",\n  \"project\": \"" + place + Program + ".vizproject\",\n  \"library\": \""
			+ Paths::ToUtf8(Library.filename()) + "\",\n  \"export\": \"" + GetExportName(Options.Kind) + "\"\n}\n");
		VizEngine::ProjectSettings project = Project;
		project.Assets = "assets";
		std::vector<VizEngine::PackSource> sources = { { Program + ".vizproject", {}, VizEngine::WriteProject("", project) } };

		for (const auto& entry : fs::recursive_directory_iterator(Resources / "shaders"))
			if (entry.is_regular_file()) sources.push_back({ "engine/" + Paths::ToUtf8(entry.path().lexically_relative(Resources).generic_u8string()), entry.path() });
		const std::vector<ExportFile> files = ListExport(Always);
		for (const ExportFile& file : files)
		{
			if (file.IsMissing) result.Warnings.push_back(file.Path + " is missing. " + file.Reason + " names it");
			else sources.push_back({ file.Path, Paths::Resolve(file.Path) });
		}

		const auto onProgress = [this](float progress) { *Progress = progress; return !*IsStopped; };
		if (Options.Pack)
		{
			result.Pack = folder / ToPath(Program + ".pack");
			if (const std::string fault = VizEngine::PackFile::Write(result.Pack, sources, onProgress); !fault.empty()) throw std::runtime_error(fault);
		}
		else
		{
			fs::create_directories(folder / "assets");
			for (size_t i = 0; i < sources.size(); i++)
			{
				const fs::path target = folder / ToPath(sources[i].Name);
				if (sources[i].File.empty()) Write(target, sources[i].Text);
				else Copy(sources[i].File, target);
				if (!onProgress(static_cast<float>(i + 1) / static_cast<float>(sources.size()))) return;
			}
		}

		std::string licenses = ReadText(Resources / "licenses.txt");
		for (const fs::path& license : FindLicenses(files))
			licenses += "\n\n========== " + Paths::ToUtf8(license.lexically_relative(Paths::Resolve("assets")).generic_u8string()) + " ==========\n\n" + ReadText(license);
		Write(folder / "LICENSES.txt", licenses);
#ifdef _MSC_VER
		CopyRuntime(folder, result);  // Chapter 73e
#endif
	}

#ifndef _WIN32
	// Waits, because we are in a thread already
	static bool RunProgram(const std::vector<std::string>& command)
	{
		Process process;
		if (!process.Start(command)) return false;
		while (process.IsRunning())
		{
			process.Read();
			std::this_thread::sleep_for(std::chrono::milliseconds(5));
		}
		return process.GetExitCode() == 0;
	}
#endif

	void GameExport::Job::Finish(const fs::path& folder, ExportResult& result) const
	{
		const std::vector<fs::path> code = { result.Program, folder / Engine.filename(), folder / Library.filename() };
#ifdef _WIN32
		if (!Project.Icon.empty())
		{
			const VizEngine::Image icon = VizEngine::Image::Read(Paths::Resolve(Project.Icon), 256);
			if (icon.IsEmpty() || !SetIcon(result.Program, icon)) result.Warnings.push_back("The program has no icon, because " + Project.Icon + " cannot be used");
		}
		// Afterwards, because Windows writes the whole file again for the icon
		if (Options.Kind == ExportOptions::Release && !RemoveConsole(result.Program)) result.Warnings.push_back("The program will open a console");
		if (Options.Kind != ExportOptions::Release)
			for (const fs::path& file : { Engine, Library })  // For the debugger
				if (const fs::path symbols = fs::path(file).replace_extension(".pdb"); fs::exists(symbols)) Copy(symbols, folder / symbols.filename());
#else
		if (Options.Kind == ExportOptions::Release)
		{
			std::vector<std::string> command = { "strip", "--strip-unneeded" };
			for (const fs::path& file : code) command.push_back(Paths::ToUtf8(file));
			if (!RunProgram(command)) result.Warnings.push_back("The program strip has failed, so the game still contains its symbols and is larger");
		}
#endif
		result.Needs = GetNeededLibraries(code);
		for (const auto& entry : fs::recursive_directory_iterator(folder))
			if (entry.is_regular_file()) result.Size += entry.file_size();
	}

	ExportResult GameExport::Job::Run() const
	{
		// The old export stays until the new one is complete
		const auto getNeighbor = [this](const char* ending) { return Target.parent_path() / ToPath("." + Program + ending); };
		const fs::path next = getNeighbor(".new"), old = getNeighbor(".old");
		ExportResult result;
		std::error_code ignored;
		try
		{
			fs::remove_all(next);
			fs::create_directories(next);
			Fill(next, result);
			if (*IsStopped) throw std::runtime_error("The export was stopped");
			Finish(next, result);

			fs::remove_all(old);
			if (const std::string fault = CheckExportFolder(Target); !fault.empty()) throw std::runtime_error(fault);
			if (fs::exists(Target)) fs::rename(Target, old);
			fs::rename(next, Target, ignored);
			if (ignored)
			{
				if (fs::exists(old)) fs::rename(old, Target);
				throw std::runtime_error(Paths::ToUtf8(Target) + " cannot be replaced: " + ignored.message());
			}
			fs::remove_all(old, ignored);
			result.Folder = Target;
			result.Program = Target / result.Program.filename();
			if (!result.Pack.empty()) result.Pack = Target / result.Pack.filename();
		}
		catch (const fs::filesystem_error& exception)
		{
			fs::remove_all(next, ignored);
			result.Fault = Paths::ToUtf8(exception.path1()) + (exception.path2().empty() ? "" : " to " + Paths::ToUtf8(exception.path2())) + ": " + exception.code().message();
		}
		catch (const std::exception& exception)
		{
			fs::remove_all(next, ignored);
			result.Fault = exception.what();
		}
		return result;
	}

	// ----- One step after the other -----

	void GameExport::Start(const ExportOptions& options, const BuildOptions& build)
	{
		if (IsWorking()) return;
		m_Options = options;
		m_Result = {};
		m_IsStopped = false;
		m_Copied = 0.0f;

		// What can be known now does not have to wait for the compiler
		std::string fault = CheckProject();
		if (fault.empty()) fault = CheckExportFolder(GetExportFolder(options) / ToPath(ReadExportSettings().GetProgram()));
		if (!fault.empty())
		{
			End(fault);
			return;
		}

		const std::string name = GetExportName(options.Kind);
		m_Build = std::make_unique<GameBuild>(Paths::GetProjectFile(), m_Package, "build/export-code/" + name);  // The build of the editor stays as it is
		m_Build->Options = build;
		m_Build->Options.Type = s_BuildTypes[std::clamp(options.Kind, 0, 2)];
		m_Build->Options.Arguments += " -DCMAKE_SKIP_RPATH=ON";  // Players do not need to know where our engine is
		m_Build->OnLine = [this](BuildLevel level, const std::string& line) { Say(level, line); };
		m_State = ExportState::Building;
		m_Build->Start();
	}

	void GameExport::Stop()
	{
		if (!IsWorking()) return;
		m_IsStopped = true;
		if (m_Build) m_Build->Stop();
		m_Zip.Stop();
		if (m_Copy.valid()) m_Copy.wait();
		m_Copy = {};
		std::error_code ignored;
		if (m_State == ExportState::Zipping) fs::remove(m_Result.Zip, ignored);
		End("The export was stopped");
	}

	void GameExport::Update()
	{
		if (m_State == ExportState::Building)
		{
			m_Build->Update(0.0);
			if (m_Build->GetState() == BuildState::Failed) End("The code cannot be built. The console says why");
			else if (!m_Build->IsWorking()) OnBuilt();
		}
		else if (m_State == ExportState::Copying && m_Copy.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
			OnCopied();
		else if (m_State == ExportState::Zipping)
		{
			m_ZipOutput += m_Zip.Read();
			if (!m_Zip.IsRunning()) End(m_Zip.GetExitCode() == 0 ? "" : "The zip file cannot be written. " + m_ZipOutput);
		}
	}

	void GameExport::OnBuilt()
	{
		Job job;
		job.Options = m_Options;
		job.Library = m_Build->FindLibrary();
		if (job.Library.empty())
		{
			End("The build has made no game. CMakeLists.txt needs vizpsyche_add_game() with the file of this project");
			return;
		}
		const ExportSettings settings = ReadExportSettings();
		job.Program = settings.GetProgram();
		job.Always = settings.Always;
		job.Target = GetExportFolder(m_Options) / ToPath(job.Program);

		// Next to the editor. The library is in lib, except on Windows
		const fs::path programs = Paths::GetProgramFile().parent_path();
		std::error_code error;
		job.Player = programs / s_Player;
		job.Engine = fs::exists(programs / s_Engine, error) ? programs / s_Engine : m_Package / "lib" / s_Engine;
		job.Resources = Paths::Resolve("resources");
		job.Project = Paths::GetProject();
		job.IsStopped = &m_IsStopped;
		job.Progress = &m_Copied;
		m_State = ExportState::Copying;
		m_Copy = std::async(std::launch::async, [job = std::move(job)] { return job.Run(); });
	}

	void GameExport::OnCopied()
	{
		m_Result = m_Copy.get();
		for (const std::string& warning : m_Result.Warnings) Say(BuildLevel::Warning, warning);
		if (!m_Result.Fault.empty() || !m_Options.Zip)
		{
			End(m_Result.Fault);
			return;
		}
		// CMake is there, because it has built the game. The folder is in the zip too, so that unpacking makes only one
		const fs::path& folder = m_Result.Folder;
		m_Result.Zip = fs::path(folder) += ".zip";
		m_ZipOutput.clear();
		m_State = ExportState::Zipping;
		if (!m_Zip.Start({ FindCMake(), "-E", "chdir", Paths::ToUtf8(folder.parent_path()), FindCMake(), "-E", "tar", "cf",
			Paths::ToUtf8(m_Result.Zip.filename()), "--format=zip", Paths::ToUtf8(folder.filename()) })) End("CMake cannot be started");
	}

	void GameExport::End(const std::string& fault)
	{
		m_Result.Fault = fault;
		m_State = fault.empty() ? ExportState::Done : ExportState::Failed;
		if (!fault.empty()) Say(BuildLevel::Error, fault);
		else Say(BuildLevel::Note, "The game is in " + Paths::ToUtf8(m_Result.Folder));
	}

	float GameExport::GetProgress() const
	{
		return m_State == ExportState::Building ? m_Build->GetProgress() : m_State == ExportState::Copying ? m_Copied.load() : 0.0f;
	}
}
