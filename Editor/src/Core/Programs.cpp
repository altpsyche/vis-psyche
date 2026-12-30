// Editor/src/Core/Programs.cpp

#include "Programs.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <thread>
#include <utility>

#ifdef _WIN32
	#include <windows.h>
#else
	#include <csignal>
	#include <fcntl.h>
	#include <sys/wait.h>
	#include <unistd.h>
#endif

namespace fs = std::filesystem;

namespace Editor
{
#ifdef _WIN32
	static fs::path ToPath(const std::string& text) { return fs::path(std::u8string(text.begin(), text.end())); }

	// Windows gives a program one text, and each program divides it itself. These are the rules that almost all of them use:
	// quotes around an argument, and before a quote, each \ and the quote itself get another \ in front
	static std::wstring JoinCommand(const std::vector<std::string>& command)
	{
		std::wstring line;
		for (const std::string& argument : command)
		{
			if (!line.empty()) line += L' ';
			line += L'"';
			size_t slashes = 0;
			for (const wchar_t c : ToPath(argument).wstring())
			{
				if (c == L'"') line.append(slashes + 1, L'\\');
				slashes = c == L'\\' ? slashes + 1 : 0;
				line += c;
			}
			line.append(slashes, L'\\');
			line += L'"';
		}
		return line;
	}

	bool StartProgram(const std::vector<std::string>& command)
	{
		std::wstring line = JoinCommand(command);  // Windows wants to write into it
		STARTUPINFOW start = { sizeof(start) };
		PROCESS_INFORMATION process = {};
		if (!CreateProcessW(nullptr, line.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &start, &process)) return false;
		CloseHandle(process.hThread);
		CloseHandle(process.hProcess);
		return true;
	}

	// ----- Process (Chapter 72j) -----

	bool Process::Start(const std::vector<std::string>& command, const std::map<std::string, std::string>& variables)
	{
		Stop();
		// Our own environment, which the other program gets as a copy
		for (const auto& [name, value] : variables) SetEnvironmentVariableW(ToPath(name).c_str(), ToPath(value).c_str());

		SECURITY_ATTRIBUTES inherit = { sizeof(inherit), nullptr, TRUE };
		HANDLE ours = nullptr, theirs = nullptr;
		if (!CreatePipe(&ours, &theirs, &inherit, 0)) return false;
		SetHandleInformation(ours, HANDLE_FLAG_INHERIT, 0);
		const HANDLE nothing = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &inherit, OPEN_EXISTING, 0, nullptr);
		STARTUPINFOW start = { sizeof(start) };
		start.dwFlags = STARTF_USESTDHANDLES;
		start.hStdInput = nothing;
		start.hStdOutput = start.hStdError = theirs;

		// Everything that it starts belongs to the job too. When the job is closed, all of them end
		m_Job = CreateJobObjectW(nullptr, nullptr);
		JOBOBJECT_EXTENDED_LIMIT_INFORMATION limit = {};
		limit.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
		SetInformationJobObject(m_Job, JobObjectExtendedLimitInformation, &limit, sizeof(limit));

		std::wstring line = JoinCommand(command);
		PROCESS_INFORMATION process = {};
		m_IsRunning = CreateProcessW(nullptr, line.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW | CREATE_SUSPENDED, nullptr, nullptr, &start, &process);
		CloseHandle(theirs);
		CloseHandle(nothing);
		m_Pipe = ours;
		if (!m_IsRunning)
		{
			Close();
			return false;
		}
		AssignProcessToJobObject(m_Job, process.hProcess);
		ResumeThread(process.hThread);
		CloseHandle(process.hThread);
		m_Process = process.hProcess;
		return true;
	}

	std::string Process::ReadPipe()
	{
		std::string text;
		char part[4096];
		DWORD count = 0;
		while (PeekNamedPipe(m_Pipe, nullptr, 0, nullptr, &count, nullptr) && count > 0 && ReadFile(m_Pipe, part, sizeof(part), &count, nullptr))
			text.append(part, count);
		return text;
	}

	std::string Process::Read()
	{
		if (!m_IsRunning) return "";
		const bool hasEnded = WaitForSingleObject(m_Process, 0) == WAIT_OBJECT_0;
		const std::string text = ReadPipe();  // Afterwards, so that nothing from before the end is lost
		if (!hasEnded) return text;
		DWORD code = 1;
		GetExitCodeProcess(m_Process, &code);
		m_ExitCode = static_cast<int>(code);
		Close();
		return text;
	}

	void Process::Stop()
	{
		if (!m_IsRunning) return;
		m_ExitCode = 1;
		Close();
	}

	void Process::Close()
	{
		for (void** handle : { &m_Job, &m_Process, &m_Pipe })
			if (void* const old = std::exchange(*handle, nullptr)) CloseHandle(old);
		m_IsRunning = false;
	}
#else
	// Before fork(), because a child must not ask for memory if another thread was asking at that moment
	static std::vector<char*> GetArguments(const std::vector<std::string>& command)
	{
		std::vector<char*> arguments;
		for (const std::string& argument : command) arguments.push_back(const_cast<char*>(argument.c_str()));
		arguments.push_back(nullptr);
		return arguments;
	}

	bool StartProgram(const std::vector<std::string>& command)
	{
		// The new program closes its end by itself. Only if it does not start, a letter comes through
		int ends[2];
		if (pipe2(ends, O_CLOEXEC) != 0) return false;
		const std::vector<char*> arguments = GetArguments(command);
		const pid_t child = fork();
		if (child == 0)
		{
			// Ctrl+C in our terminal is not for it. And its parent ends at once, so the system takes care of it
			setsid();
			if (fork() != 0) _exit(0);
			execvp(arguments[0], arguments.data());
			const char failed = 'x';
			if (write(ends[1], &failed, 1) < 0) _exit(2);
			_exit(1);
		}
		close(ends[1]);
		if (child > 0) waitpid(child, nullptr, 0);
		char letter = 0;
		const bool hasFailed = child < 0 || read(ends[0], &letter, 1) > 0;
		close(ends[0]);
		return !hasFailed;
	}

	// ----- Process (Chapter 72j) -----

	bool Process::Start(const std::vector<std::string>& command, const std::map<std::string, std::string>& variables)
	{
		Stop();
		// The first entry with a name counts
		std::vector<std::string> own;
		for (const auto& [name, value] : variables) own.push_back(name + "=" + value);
		std::vector<char*> environment = GetArguments(own);
		environment.pop_back();
		for (char** entry = environ; *entry; entry++) environment.push_back(*entry);
		environment.push_back(nullptr);

		int output[2], failure[2];
		if (pipe2(output, O_CLOEXEC) != 0) return false;
		if (pipe2(failure, O_CLOEXEC) != 0)
		{
			close(output[0]);
			close(output[1]);
			return false;
		}
		const std::vector<char*> arguments = GetArguments(command);
		m_Process = fork();
		if (m_Process == 0)
		{
			setpgid(0, 0);  // What it starts belongs to this group too, so that Stop() reaches all of them
			const int nothing = open("/dev/null", O_RDONLY);
			dup2(nothing, STDIN_FILENO);
			dup2(output[1], STDOUT_FILENO);
			dup2(output[1], STDERR_FILENO);
			execvpe(arguments[0], arguments.data(), environment.data());
			const char failed = 'x';
			if (write(failure[1], &failed, 1) < 0) _exit(2);
			_exit(1);
		}
		close(output[1]);
		close(failure[1]);
		m_Pipe = output[0];
		fcntl(m_Pipe, F_SETFL, O_NONBLOCK);  // Read() takes what is there, and does not wait for more
		char letter = 0;
		m_IsRunning = m_Process > 0 && read(failure[0], &letter, 1) == 0;
		close(failure[0]);
		if (!m_IsRunning)
		{
			if (m_Process > 0) waitpid(m_Process, nullptr, 0);
			Close();
		}
		return m_IsRunning;
	}

	std::string Process::ReadPipe()
	{
		std::string text;
		char part[4096];
		for (ssize_t count = 0; (count = read(m_Pipe, part, sizeof(part))) > 0;) text.append(part, static_cast<size_t>(count));
		return text;
	}

	std::string Process::Read()
	{
		if (!m_IsRunning) return "";
		int state = 0;
		const bool hasEnded = waitpid(m_Process, &state, WNOHANG) != 0;
		const std::string text = ReadPipe();  // Afterwards, so that nothing from before the end is lost
		if (!hasEnded) return text;
		m_ExitCode = WIFEXITED(state) ? WEXITSTATUS(state) : 1;
		Close();
		return text;
	}

	void Process::Stop()
	{
		if (!m_IsRunning) return;
		// Ninja ends its compilers itself if somebody asks it to end. If that takes too long, nobody is asked any more
		kill(-m_Process, SIGTERM);
		bool hasEnded = false;
		for (int i = 0; i < 100 && !hasEnded; i++)
		{
			hasEnded = waitpid(m_Process, nullptr, WNOHANG) != 0;
			if (!hasEnded) std::this_thread::sleep_for(std::chrono::milliseconds(10));
		}
		kill(-m_Process, SIGKILL);
		if (!hasEnded) waitpid(m_Process, nullptr, 0);
		m_ExitCode = 1;
		Close();
	}

	void Process::Close()
	{
		if (m_Pipe >= 0) close(m_Pipe);
		m_Pipe = -1;
		m_Process = 0;
		m_IsRunning = false;
	}
#endif

	// ----- Code editors (Chapter 72j) -----

	bool FindProgram(const std::string& name)
	{
#ifdef _WIN32
		wchar_t file[MAX_PATH];
		for (const wchar_t* ending : { L".exe", L".cmd" })
			if (SearchPathW(nullptr, ToPath(name).c_str(), ending, MAX_PATH, file, nullptr) > 0) return true;
		return false;
#else
		const char* variable = std::getenv("PATH");
		const std::string folders = variable ? variable : "";
		for (size_t begin = 0; begin < folders.size();)
		{
			const size_t end = std::min(folders.find(':', begin), folders.size());
			if (access((folders.substr(begin, end - begin) + "/" + name).c_str(), X_OK) == 0) return true;
			begin = end + 1;
		}
		return false;
#endif
	}

	std::vector<std::string> SplitCommand(const std::string& command)
	{
		std::vector<std::string> parts;
		std::string part;
		bool isQuoted = false, hasPart = false;
		for (const char c : command)
		{
			if (c == '"')
			{
				isQuoted = !isQuoted;
				hasPart = true;
			}
			else if (c == ' ' && !isQuoted)
			{
				if (hasPart) parts.push_back(std::exchange(part, ""));
				hasPart = false;
			}
			else
			{
				part += c;
				hasPart = true;
			}
		}
		if (hasPart) parts.push_back(part);
		return parts;
	}

	bool OpenCode(const std::string& command, const std::string& path, int line)
	{
		std::vector<std::string> parts = SplitCommand(command);
		if (parts.empty())
		{
			static const std::vector<std::vector<std::string>> s_Editors = {
				{ "code", "--goto", "{file}:{line}" },
				{ "codium", "--goto", "{file}:{line}" },
				{ "clion", "--line", "{line}", "{file}" },
				{ "kate", "--line", "{line}", "{file}" },
				{ "subl", "{file}:{line}" },
			};
			for (const std::vector<std::string>& editor : s_Editors)
				if (parts.empty() && FindProgram(editor.front())) parts = editor;
			if (parts.empty()) return false;
		}
#ifdef _WIN32
		if (parts[0] == "code" || parts[0] == "codium") parts[0] += ".cmd";
#endif
		if (line == 0) return StartProgram({ parts[0], path });
		for (std::string& part : parts)
		{
			if (const size_t place = part.find("{file}"); place != std::string::npos) part.replace(place, 6, path);
			if (const size_t place = part.find("{line}"); place != std::string::npos) part.replace(place, 6, std::to_string(line));
		}
		return StartProgram(parts);
	}

	// ----- CMake (Chapter 73e) -----

	std::string FindCMake()
	{
#ifdef _WIN32
		// Visual Studio brings one, but does not write its folder into PATH. A tool that is always at the same place knows it
		static const std::string s_Found = []() -> std::string
		{
			wchar_t programs[MAX_PATH] = L"";
			if (FindProgram("cmake") || GetEnvironmentVariableW(L"ProgramFiles(x86)", programs, MAX_PATH) == 0) return "cmake";
			const std::u8string finder = (fs::path(programs) / "Microsoft Visual Studio/Installer/vswhere.exe").make_preferred().u8string();
			Process process;
			if (!process.Start({ std::string(finder.begin(), finder.end()), "-latest", "-products", "*", "-utf8",
				"-find", "Common7\\IDE\\CommonExtensions\\Microsoft\\CMake\\CMake\\bin\\cmake.exe" })) return "cmake";
			std::string text;
			while (process.IsRunning())
			{
				text += process.Read();
				std::this_thread::sleep_for(std::chrono::milliseconds(5));
			}
			text = text.substr(0, text.find_first_of("\r\n"));
			return text.empty() ? "cmake" : text;
		}();
		return s_Found;
#else
		return "cmake";
#endif
	}
}
