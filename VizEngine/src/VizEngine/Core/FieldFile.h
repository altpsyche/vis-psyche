// VizEngine/src/VizEngine/Core/FieldFile.h
// Chapter 67c: Preferences — a JSON file for objects that are described with fields, but are no components.
// Chapter 67d: Themes and Layouts — Read() added.

#pragma once

#include "VizEngine/Core.h"
#include "VizEngine/Core/ComponentRegistry.h"

#include <deque>
#include <filesystem>
#include <string>
#include <vector>

namespace VizEngine
{
	/** One object. Its fields are described like those of a component (Chapter 58). */
	struct FieldGroup
	{
		ComponentType Type;
		void* Object = nullptr;             // Belongs to somebody else, who keeps it as long as the file
		std::vector<std::string> Defaults;  // One text for each field
	};

	/**
	 * Keeps options for the next start. Add the groups, call Load() once, and Save() after changes.
	 */
	class VizEngine_API FieldFile
	{
	public:
		/** Without a name, nothing is read or written. */
		explicit FieldFile(std::filesystem::path file) : m_File(std::move(file)) {}

		/** @param name Appears in the file, so it must stay the same */
		template <typename Object>
		ComponentBuilder<Object> AddGroup(const std::string& name, Object& object)
		{
			return ComponentBuilder<Object>(AddGroup(name, &object).Type);
		}
		/** For fields that are not in one struct. Add them to the type. */
		FieldGroup& AddGroup(const std::string& name, void* object);

		/**
		 * The values from before the call become the defaults. Then come those of the file.
		 * People edit this file, so a wrong value is a warning, and the default stays.
		 */
		void Load();

		/**
		 * Only take over the values of the file. What it does not mention stays as it is.
		 * @return False if there is no file or if it is no JSON object. Then nothing changes, also not the file
		 */
		bool Read();

		/** Writes only if something is different. What the file has for groups that we do not know stays there. */
		void Save() const;

		/** Values outside of the range of their field go to its nearest end. */
		void Clamp();

		bool IsDefault(const FieldGroup& group, size_t field) const;
		void Reset(FieldGroup& group, size_t field);

		std::deque<FieldGroup>& GetGroups() { return m_Groups; }

	private:
		std::filesystem::path m_File;
		std::deque<FieldGroup> m_Groups;  // Not a vector: a builder points into it
	};
}
