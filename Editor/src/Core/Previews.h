// Editor/src/Core/Previews.h
// Chapter 72b: Previews — a picture for each asset that somebody sees, made while nobody needs the editor.

#pragma once

#include "AssetList.h"
#include "Studio.h"

#include <VizEngine/Core/FieldFile.h>

#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace Editor
{
	/** Which pictures we have, and which one is next. Knows nothing about how they are made. */
	class PreviewList
	{
	public:
		struct Entry
		{
			std::shared_ptr<VizEngine::Texture> Picture;  // Null for a fault
			std::string Stamp;       // What it was made from. With another one, it is too old
			bool IsFaulty = false;
			double LastSeen = 0.0;
		};

		/** Somebody sees this asset right now. @return Null if it has no picture yet. An old one is better than none */
		const Entry* Want(const std::string& id, double time);

		/** Finds out what is missing or too old, of all that somebody has wanted in this frame. @param getStamp What an asset looks like now */
		void Check(const std::function<std::string(const std::string& id)>& getStamp);
		void EndFrame() { m_Wanted.clear(); }

		/** What Check() has found, in the order in which it was wanted. */
		const std::vector<std::string>& GetWaiting() const { return m_Waiting; }
		void ClearWaiting() { m_Waiting.clear(); }

		/** Also ends the waiting. */
		void Set(const std::string& id, Entry entry);

		/** Forgets the ones that nobody has seen for the longest time. */
		void Shrink(size_t count);

		size_t GetCount() const { return m_Entries.size(); }

	private:
		std::map<std::string, Entry> m_Entries;
		std::vector<std::string> m_Wanted;
		std::vector<std::string> m_Waiting;
	};

	/** From which side the user wants to see an asset. In a file, for each project. */
	class PreviewAngles
	{
	public:
		explicit PreviewAngles(std::filesystem::path file) : m_File(std::move(file)) {}

		void Load();
		StudioAngle Get(const std::string& id) const;
		bool IsChanged(const std::string& id) const { return m_Angles.contains(id); }
		void Set(const std::string& id, const StudioAngle& angle);  // Writes the file
		void Reset(const std::string& id);

	private:
		void Save() const;

		std::filesystem::path m_File;
		std::map<std::string, StudioAngle> m_Angles;
	};

	struct PreviewOptions
	{
		bool Show = true;
		glm::vec3 Background{ 0.07f };
	};

	class Previews
	{
	public:
		PreviewOptions Options;
		PreviewAngles Angles;

		explicit Previews(std::filesystem::path angles) : Angles(std::move(angles)) {}

		static bool CanShow(AssetKind kind);

		/** Once per frame for each asset that is visible. Null: no picture, or not yet. The first row is the lowest one. */
		const VizEngine::Texture* Get(const std::string& id, double time);
		bool IsFaulty(const std::string& id, double time);

		/**
		 * Once per frame, also if nobody wants pictures. Does the next piece of the work.
		 * @param hasInput The user does something. Loading an asset can take half a second, so we wait for a pause
		 * @param canLoad False while a game plays
		 */
		void Update(double time, bool hasInput, bool canLoad);

		bool IsWorking() const { return m_IsQuiet && !m_List.GetWaiting().empty(); }
		size_t CountWaiting() const { return m_List.GetWaiting().size(); }

		// One asset can be turned, and its picture follows in each frame
		void StartTurning(const std::string& id, double time);
		void Turn(float yaw, float pitch);
		void StopTurning(double time);
		const std::string& GetTurned() const { return m_Turned; }

	private:
		std::string GetStamp(const std::string& id) const;
		void Take(const std::string& id, double time);
		void MakeNext(double time);

		Studio m_Studio;
		PreviewList m_List;
		std::string m_Drawn;      // Is in the studio, and in the picture after this frame
		std::string m_Turned;
		StudioAngle m_TurnedAngle;

		std::map<std::string, std::string> m_Materials;  // Files with values that nobody has saved yet
		double m_LastInput = 0.0;
		double m_NextCheck = 0.0;
		bool m_IsQuiet = false;
		bool m_HasLoaded = false;
	};
}
