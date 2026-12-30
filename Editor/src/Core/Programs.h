// Editor/src/Core/Programs.h
// Chapter 72i: Creating and Opening Projects — starts other programs, and this one again.
// Chapter 72j: Building the Code — Process, FindProgram and OpenCode.
// Chapter 73e: Versions and Tools — FindCMake.

#pragma once

#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace Editor
{
	/**
	 * The program goes its own way: it does not end with ours, and nobody waits for it.
	 * @param command The program and its arguments, in UTF-8. Without a path, the system looks for it
	 * @return False if there is no such program
	 */
	bool StartProgram(const std::vector<std::string>& command);

	/** Is there a program with this name in the folders of PATH? (Chapter 72j) */
	bool FindProgram(const std::string& name);

	/** "code --goto {file}:{line}" in parts. Text in quotes stays together. */
	std::vector<std::string> SplitCommand(const std::string& command);

	/**
	 * @param command With {file} and {line}. Empty: the first code editor that we find, or false
	 * @param line 0: the path is a folder
	 */
	bool OpenCode(const std::string& command, const std::string& path, int line);

	/** A program that works for us. We read what it writes, and never wait for it (Chapter 72j). */
	class Process
	{
	public:
		Process() = default;
		~Process() { Stop(); }
		Process(const Process&) = delete;
		Process& operator=(const Process&) = delete;

		/** @param variables Of the environment, in addition to ours. @return False if there is no such program */
		bool Start(const std::vector<std::string>& command, const std::map<std::string, std::string>& variables = {});

		/** What it has written since the last call, normal output and errors in one text. Notices the end too. */
		std::string Read();

		bool IsRunning() const { return m_IsRunning; }
		int GetExitCode() const { return m_ExitCode; }  // After the end. 0: all went well

		/** With all programs that it has started itself. */
		void Stop();

	private:
		std::string ReadPipe();
		void Close();

		bool m_IsRunning = false;
		int m_ExitCode = 0;
#ifdef _WIN32
		void* m_Process = nullptr;
		void* m_Job = nullptr;
		void* m_Pipe = nullptr;
#else
		int m_Process = 0;
		int m_Pipe = -1;
#endif
	};

	/** "cmake". On Windows, if there is none in PATH, the one inside of Visual Studio, with its path (Chapter 73e). */
	std::string FindCMake();
}
