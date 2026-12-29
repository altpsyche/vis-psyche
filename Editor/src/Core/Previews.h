// Editor/src/Core/Previews.h
// Chapter 72b: Previews — a picture for each asset that somebody sees, made while nobody needs the editor.
// Chapter 72c: Thumbnails — pictures stay in a folder, and threads read them, textures and skies. Also scenes.
// Chapter 72d: Changing Files — PreviewAngles::Rename.
// Chapter 72i: Creating and Opening Projects — OnScenePicture.

#pragma once

#include "AssetFiles.h"
#include "AssetList.h"
#include "Studio.h"

#include <VizEngine/Core/FieldFile.h>
#include <VizEngine/Core/Image.h>

#include <filesystem>
#include <functional>
#include <future>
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
			std::shared_ptr<VizEngine::Texture> Picture;  // Null for a fault, and for a scene that nobody has saved yet
			std::string Stamp;       // What it was made from. With another one, it is too old
			bool IsFaulty = false;
			double LastSeen = 0.0;
		};

		/** Somebody sees this asset right now. @return Null if it has no picture yet. An old one is better than none */
		const Entry* Want(const std::string& id, double time);

		/**
		 * Finds out what is missing or too old, of all that somebody has wanted in this frame.
		 * @param getStamp What an asset looks like now. Empty if nobody knows it yet. Then it does not wait
		 */
		void Check(const std::function<std::string(const std::string& id)>& getStamp);
		const std::vector<std::string>& GetWanted() const { return m_Wanted; }
		void EndFrame() { m_Wanted.clear(); }

		/** What Check() has found, in the order in which it was wanted. */
		const std::vector<std::string>& GetWaiting() const { return m_Waiting; }

		/** Also ends the waiting. */
		void Set(const std::string& id, Entry entry);

		/** Forgets the ones that nobody has seen for the longest time. Never one that is visible, or it would come again at once. */
		void Shrink(size_t count, double time);
		void Clear() { m_Entries.clear(); }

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
		void Rename(const NewNames& names);  // Chapter 72d

	private:
		void Save() const;

		std::filesystem::path m_File;
		std::map<std::string, StudioAngle> m_Angles;
	};

	struct PreviewOptions
	{
		bool Show = true;
		glm::vec3 Background{ 0.07f };
		// Chapter 72c
		bool ShowLarge = true;     // At the mouse
		float LargeSize = 20.0f;   // In letters
		bool Keep = true;          // In a folder, for the next start
		int Limit = 500;           // Megabytes
	};

	class Previews
	{
	public:
		PreviewOptions Options;
		PreviewAngles Angles;

		/** @param folder For the pictures of all projects (Chapter 72c) */
		Previews(std::filesystem::path angles, std::filesystem::path folder) : Angles(std::move(angles)), m_Folder(std::move(folder)) {}

		static bool CanShow(AssetKind kind);
		static bool CanTurn(AssetKind kind);  // What the studio shows (Chapter 72c)

		/** Once per frame for each asset that is visible. Null: no picture, or not yet. The first row is the lowest one. */
		const VizEngine::Texture* Get(const std::string& id, double time);
		bool IsFaulty(const std::string& id, double time);

		/**
		 * Once per frame, also if nobody wants pictures. Does the next piece of the work.
		 * @param hasInput The user does something. Loading an asset can take half a second, so we wait for a pause
		 * @param canLoad False while a game plays
		 */
		void Update(double time, bool hasInput, bool canLoad);

		bool IsWorking() const { return !m_Reading.empty() || !m_SavedScene.empty() || (m_IsQuiet && !m_Next.empty()); }
		size_t CountWaiting() const { return m_List.GetWaiting().size(); }

		// One asset can be turned, and its picture follows in each frame
		void StartTurning(const std::string& id, double time);
		void Turn(float yaw, float pitch) { m_TurnedAngle.Turn(yaw, pitch); }
		void StopTurning(double time);
		const std::string& GetTurned() const { return m_Turned; }

		// Chapter 72c
		/** The next frame gives the picture of the scene that is open. @param camera For a square picture */
		void TakeScene(const std::string& path, const VizEngine::Camera& camera);
		std::function<void(const VizEngine::Image& picture)> OnScenePicture;  // Somebody else can use it too (Chapter 72i)
		void DeleteAll();

		/** Null if nobody has wanted a picture of it, or not yet. */
		const FilesBehind* GetFiles(const std::string& id) const;

	private:
		std::string GetStamp(const std::string& id) const;
		void Take(const std::string& id, double time);
		void MakeNext(double time);

		// Chapter 72c
		struct Reading
		{
			std::string Stamp;
			std::future<VizEngine::Image> Picture;
			bool IsNew = false;  // Not from the folder
		};
		void Show(const std::string& id, const std::string& stamp, VizEngine::Image picture, double time);
		void Keep(const std::string& id, const std::string& stamp, const VizEngine::Image& picture);
		void ReadMaterials(double time);
		void CheckFiles(double time);
		void StartReading(double time);
		void FinishReading(double time);
		void FinishScene(double time);

		Studio m_Studio;
		PreviewList m_List;
		std::string m_Drawn;      // Is in the studio, and in the picture after this frame
		std::string m_Turned;
		StudioAngle m_TurnedAngle;

		std::map<std::string, std::string> m_Materials;  // Files with values that nobody has saved yet
		double m_LastInput = 0.0;
		double m_NextMaterials = 0.0;
		bool m_IsQuiet = false;
		bool m_HasLoaded = false;
		std::string m_Next;       // For the main thread, as soon as it is quiet

		// Chapter 72c
		std::filesystem::path m_Folder;
		const std::filesystem::file_time_type m_Start = std::filesystem::file_time_type::clock::now();
		std::map<std::string, FilesBehind> m_Files;      // Of the assets that somebody sees
		double m_NextCheck = 0.0;
		bool m_HasCleaned = false;
		std::string m_SavedScene;
		VizEngine::RenderView* m_SceneView = nullptr;    // Only until the picture is there

		// The destructor of a future waits for its thread, so they come last
		AssetFiles m_AssetFiles;                         // Belongs to the thread of m_Checking
		std::future<std::map<std::string, FilesBehind>> m_Checking;
		std::map<std::string, Reading> m_Reading;
		std::vector<std::future<void>> m_Writing;
	};
}
