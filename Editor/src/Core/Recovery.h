// Editor/src/Core/Recovery.h
// Chapter 67f: Never Losing Work — a second copy of what is not saved, for the case that the editor crashes.
// Chapter 70c: Values of Materials — also of materials.

#pragma once

#include "SceneDocument.h"

#include <VizEngine/Core/FieldFile.h>

#include <filesystem>
#include <string>

namespace Editor
{
	struct RecoveryOptions
	{
		bool Enabled = true;
		int Seconds = 10;
	};

	/**
	 * One file in the folder of the user, never the scene file itself. It exists only as long as something is not saved.
	 * So a file at the start means that the last editor did not end normally.
	 */
	class Recovery
	{
	public:
		RecoveryOptions Options;

		/** @param file Empty: nothing is read or written */
		explicit Recovery(std::filesystem::path file) : m_File(std::move(file)) {}

		/** For the open project. Another folder with a project of the same name has another file. */
		static std::filesystem::path GetProjectFile();

		/** At the start. @return True if there is something to bring back */
		bool Find();

		// What Find() has found
		const std::string& GetPath() const { return m_Path; }  // Of the scene. Empty if it had no file
		const std::string& GetText() const { return m_Text; }
		const std::string& GetMaterialText() const { return m_Materials; }  // For Assets::ReadChangedMaterials() (Chapter 70c)
		std::string GetAge() const;       // Such as "3 minutes ago"
		bool IsSceneNewer() const;        // Somebody has written the scene file after the recovery

		/**
		 * Call it in each frame. Writes the file from time to time, and deletes it when the scene is saved.
		 * @param now Seconds, of a clock that never stops
		 */
		void Update(double now, const SceneDocument& document);

		/** At once, before something dangerous. Not if the scene is saved, or if it cannot be. */
		void Write(const SceneDocument& document);

		/** The project has another name. The next start looks for this file (Chapter 73). */
		void MoveTo(const std::filesystem::path& file);

		/** Delete the file, if it is ours. */
		void Clear();

		void DescribeOptions(VizEngine::FieldFile& file);

	private:
		void Describe(VizEngine::FieldFile& file);

		std::filesystem::path m_File;
		std::string m_Path;
		std::string m_Text;     // Of the last writing, or what Find() has found
		std::string m_Materials;
		bool m_IsOurs = false;  // A second editor does not delete the file of the first one
		double m_Next = 0.0;
	};

	/** @param seconds Less than a minute is "just now" */
	std::string WriteAge(long long seconds);
}
