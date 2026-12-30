// Editor/src/Core/ExportCommand.h
// Chapter 73c: Export — Editor --export Release MyGame.vizproject, for scripts and servers. Opens no window.
// Chapter 73d: Pack Files — --loose for a game without a pack.

#pragma once

#include "GameExport.h"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace Editor
{
	struct ExportCommand
	{
		static constexpr const char* Argument = "--export";
		static constexpr const char* Usage = "Editor --export Release|Test|Debug MyGame.vizproject [--to folder] [--zip] [--loose]";

		ExportOptions Options;
		std::string Project;

		/** @param arguments Those after --export. @return Nothing if they make no sense */
		static std::optional<ExportCommand> Read(const std::vector<std::string>& arguments);

		/**
		 * The project is open and the log is there. Returns when the game is ready.
		 * @return False if something has failed. The log says what
		 */
		bool Run() const;
	};
}
