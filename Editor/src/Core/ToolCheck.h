// Editor/src/Core/ToolCheck.h
// Chapter 73e: Versions and Tools — are CMake and a compiler there, before somebody needs them?

#pragma once

#include "GameBuild.h"
#include "Programs.h"

#include <filesystem>
#include <string>
#include <utility>

namespace Editor
{
	enum class ToolState { None, Checking, Ready, NoCMake, OldCMake, NoCompiler, OtherCompiler, Failed };

	struct ToolReport
	{
		ToolState State = ToolState::None;
		std::string Text;    // For the user: "CMake 4.2.1, GCC 16.2.1", or what is missing
		std::string Output;  // Of CMake
	};

	/** What the output of CMake means. @param exitCode 0: all went well */
	ToolReport ReadToolReport(int exitCode, const std::string& output);

	/**
	 * The command that installs what a game needs.
	 * @param system The text of /etc/os-release
	 * @return Empty if we do not know this system
	 */
	std::string GetInstallCommand(const std::string& system);

	/** CMake prepares a tiny project with our package. So the answer is the one of a real build, and we need no rules of our own. */
	class ToolCheck
	{
	public:
		/** @param folder For the tiny project. @param package See FindPackage() */
		ToolCheck(std::filesystem::path folder, std::filesystem::path package) : m_Folder(std::move(folder)), m_Package(std::move(package)) {}

		void Start(const BuildOptions& options);

		/** In each frame. */
		void Update();

		bool IsWorking() const { return m_Report.State == ToolState::Checking; }
		const ToolReport& Get() const { return m_Report; }

	private:
		std::filesystem::path m_Folder;
		std::filesystem::path m_Package;
		Process m_Process;
		ToolReport m_Report;
	};
}
