// Editor/src/Core/GameBuild.cpp

#include "GameBuild.h"

#include <VizEngine/Core/GameLibrary.h>
#include <VizEngine/Core/Paths.h>

#include <algorithm>
#include <chrono>
#include <fstream>
#include <iterator>
#include <thread>
#include <utility>

namespace fs = std::filesystem;

namespace Editor
{
	using VizEngine::Paths;

	static constexpr const char* s_Types[] = { "Debug", "Release", "RelWithDebInfo" };
	static constexpr const char* s_Notes = "editor-arguments.txt";  // What CMake was called with

	static std::string ReadText(const fs::path& file)
	{
		std::ifstream stream(file, std::ios::binary);
		return stream ? std::string(std::istreambuf_iterator<char>(stream), {}) : "";
	}

	fs::path FindPackage(const fs::path& program)
	{
		// <package>/bin/Editor, or <build folder>/bin/Debug/Editor.exe with Visual Studio
		std::error_code error;
		fs::path folder = program.parent_path();
		for (int i = 0; i < 3; i++, folder = folder.parent_path())
			if (fs::exists(folder / "lib/cmake/VizPsyche/VizPsycheConfig.cmake", error)) return folder;
		return {};
	}

	std::string GetUsualCompiler()
	{
		const std::string kind = VP_COMPILER;
		if (kind == "GCC") return "g++";
		if (kind == "Clang") return "clang++";
		return "";  // On Windows, CMake asks Visual Studio
	}

	bool HasGameCode(const fs::path& folder)
	{
		const std::string text = ReadText(folder / "CMakeLists.txt");
		return text.find("vizpsyche_add_game(") != std::string::npos && text.find("find_package(VizPsyche") != std::string::npos;
	}

	uint64_t GetCodeStamp(const fs::path& folder)
	{
		static const std::set<std::string> endings = { ".cpp", ".cc", ".cxx", ".c", ".h", ".hpp", ".inl", ".cmake", ".txt" };
		uint64_t stamp = 1;
		std::error_code error, unknown;
		fs::recursive_directory_iterator i(folder, fs::directory_options::skip_permission_denied, error);
		for (const fs::recursive_directory_iterator end; !error && i != end; i.increment(error))
		{
			if (i->is_directory(unknown))
			{
				// The assets can be many, and a build folder changes with each build
				const std::string name = Paths::ToUtf8(i->path().filename());
				if (name.starts_with('.') || name == "assets" || name == "build" || fs::exists(i->path() / "CMakeCache.txt", unknown)) i.disable_recursion_pending();
				continue;
			}
			if (!endings.contains(Paths::ToUtf8(i->path().extension()))) continue;
			// The order of the files does not matter, so the numbers are added
			const std::string file = Paths::ToUtf8(i->path()) + "|" + std::to_string(i->last_write_time(unknown).time_since_epoch().count());
			stamp += std::hash<std::string>()(file);
		}
		return stamp;
	}

	std::string GetEngineType() { return EDITOR_BUILD_TYPE; }

	GameBuild::GameBuild(const fs::path& projectFile, fs::path package, const fs::path& folder)
		: m_ProjectFile(projectFile), m_Project(projectFile.parent_path()), m_Folder(m_Project / folder), m_Package(std::move(package))
	{
		m_IsPossible = !m_Package.empty() && HasGameCode(m_Project);
	}

	// ----- The commands -----

	static std::string GetTypeName(int type) { return s_Types[std::clamp(type, 0, 2)]; }

	std::string GameBuild::GetType() const { return GetTypeName(Options.Type); }

	std::vector<std::string> GetCMakeArguments(const fs::path& project, const fs::path& build, const fs::path& package, const BuildOptions& options)
	{
		std::vector<std::string> arguments = { "-S", Paths::ToUtf8(project), "-B", Paths::ToUtf8(build),
			"-DCMAKE_PREFIX_PATH=" + Paths::ToUtf8(package.generic_u8string()), "-DCMAKE_BUILD_TYPE=" + GetTypeName(options.Type), "-DVIZPSYCHE_ENGINE_TYPE=" EDITOR_BUILD_TYPE };
		if (const std::string compiler = options.Compiler.empty() ? GetUsualCompiler() : options.Compiler; !compiler.empty())
			arguments.push_back("-DCMAKE_CXX_COMPILER=" + compiler);
		for (std::string& more : SplitCommand(options.Arguments)) arguments.push_back(std::move(more));
		return arguments;
	}

	std::vector<std::string> GameBuild::GetArguments() const { return GetCMakeArguments(m_Project, m_Folder, m_Package, Options); }

	void GameBuild::Start()
	{
		if (!m_IsPossible) return;
		if (IsWorking())
		{
			m_WantsAnother = true;
			return;
		}
		m_State = BuildState::Working;
		m_WantsAnother = false;
		if (OnStart) OnStart();
		m_Progress = 0.0f;
		m_Mistakes.clear();
		m_Warnings.clear();
		m_Built = m_Seen = GetCodeStamp(m_Project);

		std::string notes;
		std::vector<std::string> command = { FindCMake() };
		for (const std::string& argument : GetArguments())
		{
			notes += argument + "\n";
			command.push_back(argument);
		}
		m_IsConfiguring = ReadText(m_Folder / s_Notes) != notes;
		if (!m_IsConfiguring)
		{
			GoOn();
			return;
		}
		// CMake keeps its first compiler, so other arguments need an empty folder. Only one that CMake has made is deleted
		std::error_code error;
		if (fs::exists(m_Folder / "CMakeCache.txt", error)) fs::remove_all(m_Folder, error);
		if (OnLine) OnLine(BuildLevel::Note, "CMake prepares the build in " + Paths::ToUtf8(m_Folder));
		Run(command);
	}

	void GameBuild::StartAgain()
	{
		Stop();
		std::error_code error;
		fs::remove(m_Folder / s_Notes, error);
		Start();
	}

	void GameBuild::Stop()
	{
		if (!IsWorking()) return;
		m_WantsAnother = false;
		m_Process.Stop();
		if (OnLine) OnLine(BuildLevel::Warning, "The build was stopped");
		End(BuildState::Failed);
	}

	void GameBuild::Run(const std::vector<std::string>& command)
	{
		// GetBuildLevel() only knows English
		if (m_Process.Start(command, { { "LC_ALL", "C.UTF-8" }, { "VSLANG", "1033" } })) return;
		TakeLine(command.front() + ": error: this program cannot be started. Is it installed, and is its folder in PATH?");
		End(BuildState::Failed);
	}

	// CMake is done, or has nothing to do
	void GameBuild::GoOn()
	{
		m_IsConfiguring = false;
		const unsigned int threads = std::max(std::thread::hardware_concurrency(), 2u) - 1;  // One stays for the editor
		Run({ FindCMake(), "--build", Paths::ToUtf8(m_Folder), "--config", GetType(), "--parallel", std::to_string(threads) });
	}

	void GameBuild::End(BuildState state)
	{
		m_State = state;
		m_Rest.clear();
		if (OnEnd) OnEnd();
	}

	// ----- In each frame -----

	void GameBuild::Update(double now)
	{
		if (!m_IsPossible) return;
		if (IsWorking())
			TakeOutput();
		else if (m_WantsAnother)
			Start();
		else
			LookForChanges(now);
	}

	void GameBuild::TakeOutput()
	{
		m_Rest += m_Process.Read();
		const bool hasEnded = !m_Process.IsRunning();
		if (hasEnded && !m_Rest.empty() && !m_Rest.ends_with('\n')) m_Rest += '\n';
		size_t begin = 0;
		for (size_t end = 0; (end = m_Rest.find('\n', begin)) != std::string::npos; begin = end + 1)
		{
			std::string line = m_Rest.substr(begin, end - begin);
			while (line.ends_with('\r')) line.pop_back();
			TakeLine(line);
		}
		m_Rest.erase(0, begin);
		if (!hasEnded) return;

		if (m_Process.GetExitCode() != 0)
		{
			if (m_IsConfiguring && OnLine && m_Mistakes.empty()) OnLine(BuildLevel::Error, "CMake has failed");
			End(BuildState::Failed);
		}
		else if (m_IsConfiguring)
		{
			std::string notes;
			for (const std::string& argument : GetArguments()) notes += argument + "\n";
			std::ofstream(m_Folder / s_Notes, std::ios::binary) << notes;
			GoOn();
		}
		else
			End(BuildState::Done);
	}

	void GameBuild::TakeLine(std::string line)
	{
		if (line.empty()) return;
		// "src/Game.cpp:12: error" is easier to read than the complete path. FindFile() knows where it is
		for (const std::string& folder : { Paths::ToUtf8(m_Project / ""), Paths::ToUtf8((m_Project / "").generic_u8string()) })
			for (size_t place = 0; (place = line.find(folder, place)) != std::string::npos;) line.erase(place, folder.size());
		if (const auto progress = GetBuildProgress(line)) m_Progress = *progress;
		const BuildLevel level = GetBuildLevel(line);
		if (level == BuildLevel::Error && !m_Mistakes.insert(line).second) return;
		if (level == BuildLevel::Warning && !m_Warnings.insert(line).second) return;
		if (OnLine) OnLine(level, line);
	}

	void GameBuild::LookForChanges(double now)
	{
		if (m_Look.valid())
		{
			if (m_Look.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
			// The same in two looks: nobody is still saving
			const uint64_t seen = m_Look.get();
			const bool isQuiet = std::exchange(m_Seen, seen) == seen;
			if (m_Built == 0) m_Built = seen;
			if (Options.WhenSaved && isQuiet && seen != m_Built) Start();
			return;
		}
		if (now < m_NextLook) return;
		m_NextLook = now + 0.5;
		m_Look = std::async(std::launch::async, GetCodeStamp, m_Project);
	}

	// ----- What the build has made -----

	fs::path GameBuild::FindLibrary() const
	{
		// Visual Studio has a folder for each type, so there can be several. The newest one counts
		fs::path newest;
		fs::file_time_type newestTime;
		std::error_code error;
		fs::recursive_directory_iterator i(m_Folder, error);
		for (const fs::recursive_directory_iterator end; !error && i != end; i.increment(error))
		{
			const std::string name = Paths::ToUtf8(i->path().filename());
			if (name == "CMakeFiles") i.disable_recursion_pending();
			if (!name.ends_with(".paths.json")) continue;
			const fs::path library = Paths::ReadGameLibrary(i->path(), m_ProjectFile);
			std::error_code missing;
			const fs::file_time_type time = fs::last_write_time(fs::path(library) += ".stamp", missing);  // Chapter 66e
			if (library.empty() || missing || (!newest.empty() && time <= newestTime)) continue;
			newest = library;
			newestTime = time;
		}
		return newest;
	}

	fs::path GameBuild::FindFile(const std::string& name) const
	{
		const fs::path file(std::u8string(name.begin(), name.end()));
		for (const fs::path& folder : { m_Project, m_Folder })
		{
			std::error_code error;
			if (fs::is_regular_file(folder / file, error)) return (folder / file).lexically_normal();  // A complete path replaces the folder
		}
		return {};
	}

	void DescribeBuildOptions(VizEngine::FieldFile& file, BuildOptions& options)
	{
		file.AddGroup("Code", options)
			.Field("Build at the Start", &BuildOptions::AtOpening).Help("When a project is opened. Only what has changed")
			.Field("Build After Saving", &BuildOptions::WhenSaved).Help("As soon as another program has written a source file")
			.Choice("Build Type", &BuildOptions::Type, { std::begin(s_Types), std::end(s_Types) }).Help("Debug: slow, but the debugger shows everything. Another type builds everything again")
			.Field("Show the Console", &BuildOptions::ShowConsole).Help("After a mistake")
			.Field("Compiler", &BuildOptions::Compiler).Help("Such as clang++. Empty: the kind that has built the editor. The engine refuses games from other kinds")
			.Field("Arguments for CMake", &BuildOptions::Arguments).Help("Such as -G Ninja")
			.Field("Code Editor", &BuildOptions::CodeEditor).Help("A command with {file} and {line}, such as: code --goto {file}:{line}. Empty: the first one of VS Code, VSCodium, CLion, Kate and Sublime Text that is there");
	}
}
