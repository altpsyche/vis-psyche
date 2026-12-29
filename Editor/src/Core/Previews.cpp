// Editor/src/Core/Previews.cpp

#include "Previews.h"
#include "PictureFolder.h"

#include <VizEngine/Core/Assets.h>
#include <VizEngine/Core/Paths.h>
#include <VizEngine/Engine.h>
#include <VizEngine/Renderer/RenderView.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <utility>

namespace fs = std::filesystem;

namespace Editor
{
	using VizEngine::Assets;
	using VizEngine::Image;

	static constexpr double s_Pause = 0.3;       // Seconds without mouse and keys
	static constexpr size_t s_MaxPictures = 100; // 1.4 MB each
	static constexpr size_t s_MaxThreads = 4;    // For reading (Chapter 72c)

	// =========================================================================
	// The List
	// =========================================================================

	const PreviewList::Entry* PreviewList::Want(const std::string& id, double time)
	{
		if (std::find(m_Wanted.begin(), m_Wanted.end(), id) == m_Wanted.end())
			m_Wanted.push_back(id);
		const auto found = m_Entries.find(id);
		if (found == m_Entries.end()) return nullptr;
		found->second.LastSeen = time;
		return &found->second;
	}

	void PreviewList::Check(const std::function<std::string(const std::string& id)>& getStamp)
	{
		m_Waiting.clear();
		for (const std::string& id : m_Wanted)
		{
			const auto found = m_Entries.find(id);
			const std::string stamp = getStamp(id);
			if (!stamp.empty() && (found == m_Entries.end() || found->second.Stamp != stamp))
				m_Waiting.push_back(id);
		}
	}

	void PreviewList::Set(const std::string& id, Entry entry)
	{
		std::erase(m_Waiting, id);
		m_Entries[id] = std::move(entry);
	}

	void PreviewList::Shrink(size_t count, double time)
	{
		while (m_Entries.size() > count)
		{
			const auto oldest = std::min_element(m_Entries.begin(), m_Entries.end(),
				[](const auto& a, const auto& b) { return a.second.LastSeen < b.second.LastSeen; });
			if (oldest->second.LastSeen >= time) return;
			m_Entries.erase(oldest);
		}
	}

	// =========================================================================
	// The Angles
	// =========================================================================

	// Two lists of the same length, because a field cannot be a map (Chapter 70d)
	struct SavedAngles
	{
		std::vector<std::string> Assets;
		std::vector<glm::vec3> Angles;  // Yaw, pitch and 0
	};

	static void Describe(VizEngine::FieldFile& file, SavedAngles& angles)
	{
		// A group for each project, as in BrowserPlaces.cpp
		file.AddGroup(VizEngine::Paths::ToUtf8(VizEngine::Paths::Resolve("assets")), angles)
			.Field("Assets", &SavedAngles::Assets)
			.Field("Angles", &SavedAngles::Angles);
	}

	void PreviewAngles::Load()
	{
		SavedAngles saved;
		VizEngine::FieldFile file(m_File);
		Describe(file, saved);
		file.Read();
		m_Angles.clear();
		for (size_t i = 0; i < std::min(saved.Assets.size(), saved.Angles.size()); i++)
			m_Angles[saved.Assets[i]] = { saved.Angles[i].x, saved.Angles[i].y };
	}

	void PreviewAngles::Save() const
	{
		SavedAngles saved;
		for (const auto& [id, angle] : m_Angles)
		{
			saved.Assets.push_back(id);
			saved.Angles.push_back({ angle.Yaw, angle.Pitch, 0.0f });
		}
		VizEngine::FieldFile file(m_File);
		Describe(file, saved);
		file.Save();
	}

	StudioAngle PreviewAngles::Get(const std::string& id) const
	{
		const auto found = m_Angles.find(id);
		return found != m_Angles.end() ? found->second : StudioAngle();
	}

	void PreviewAngles::Set(const std::string& id, const StudioAngle& angle)
	{
		m_Angles[id] = angle;
		Save();
	}

	void PreviewAngles::Reset(const std::string& id)
	{
		if (m_Angles.erase(id) > 0)
			Save();
	}

	// Chapter 72d
	void PreviewAngles::Rename(const NewNames& names)
	{
		for (const auto& [id, angle] : std::exchange(m_Angles, {})) m_Angles[GetNewName(id, names)] = angle;
		Save();
	}

	// =========================================================================
	// The Pictures
	// =========================================================================

	bool Previews::CanShow(AssetKind kind)
	{
		return CanTurn(kind) || kind == AssetKind::Texture || kind == AssetKind::Sky || kind == AssetKind::Scene;
	}

	bool Previews::CanTurn(AssetKind kind)
	{
		return kind == AssetKind::Model || kind == AssetKind::Prefab || kind == AssetKind::Mesh || kind == AssetKind::Material;
	}

	const VizEngine::Texture* Previews::Get(const std::string& id, double time)
	{
		if (!Options.Show) return nullptr;
		const PreviewList::Entry* entry = m_List.Want(id, time);
		if (id == m_Turned && m_Studio.IsFilled() && m_Drawn == id)
			return m_Studio.GetPicture().get();
		return entry ? entry->Picture.get() : nullptr;
	}

	bool Previews::IsFaulty(const std::string& id, double time)
	{
		const PreviewList::Entry* entry = Options.Show ? m_List.Want(id, time) : nullptr;
		return entry && entry->IsFaulty;
	}

	std::string Previews::GetStamp(const std::string& id) const
	{
		const AssetKind kind = GetAssetKind(id);
		if (kind == AssetKind::Scene) return "As it was saved";  // Until somebody saves it again
		const FilesBehind* files = GetFiles(id);
		if (!files) return "";  // A thread finds it out
		std::string stamp = files->Stamp;
		if (!CanTurn(kind)) return stamp;

		const StudioAngle angle = id == m_Turned ? m_TurnedAngle : Angles.Get(id);
		for (const float value : { angle.Yaw, angle.Pitch, Options.Background.x, Options.Background.y, Options.Background.z })
			stamp += std::to_string(value) + " ";
		for (const auto& [file, values] : m_Materials)
			if (std::find(files->Files.begin(), files->Files.end(), file) != files->Files.end()) stamp += values;
		return stamp;
	}

	// The picture of the view belongs to the next asset soon, so this one gets a texture of its own
	void Previews::Take(const std::string& id, double time)
	{
		const auto& picture = m_Studio.GetPicture();
		if (!m_Studio.IsFilled() || !picture) return;
		Image image{ picture->GetWidth(), picture->GetHeight(), picture->ReadPixels() };
		image.Flip();
		const std::string stamp = GetStamp(id);

		// Models are not loaded again when their file changes (Chapter 57). So only what is older than this program is
		// surely what we see. Nobody has saved the values in m_Materials
		const FilesBehind* files = GetFiles(id);
		const bool isUnsaved = files && std::any_of(files->Files.begin(), files->Files.end(), [this](const std::string& file) { return m_Materials.contains(file); });
		if (files && files->Newest < m_Start && !isUnsaved)
			Keep(id, stamp, image);
		Show(id, stamp, std::move(image), time);
	}

	void Previews::Update(double time, bool hasInput, bool canLoad)
	{
		if (hasInput)
		{
			// Somebody may change a material
			m_LastInput = time;
			m_NextMaterials = 0.0;
		}
		m_IsQuiet = canLoad && time - m_LastInput >= s_Pause;
		m_Studio.Background = Options.Background;
		if (!std::exchange(m_HasCleaned, true) && Options.Keep)
			m_Writing.push_back(std::async(std::launch::async, ShrinkFolder, m_Folder, 1000000ull * Options.Limit));

		// First what is done, with the stamps of the last frame
		if (m_Turned.empty() && !m_Drawn.empty())
			Take(std::exchange(m_Drawn, {}), time);
		FinishScene(time);
		FinishReading(time);

		ReadMaterials(time);
		CheckFiles(time);
		m_List.Check([this](const std::string& id) { return GetStamp(id); });
		StartReading(time);

		if (!m_Turned.empty())
		{
			if (m_Studio.Look(m_TurnedAngle))
				m_Drawn = m_Turned;
			else
				StopTurning(time);  // The game was loaded again, and the studio is empty
		}
		else
		{
			if (m_IsQuiet && !m_Next.empty())
				MakeNext(time);
			if (m_Drawn.empty())
				m_Studio.Clear();

			// Only the pictures needed them. Many models would fill the memory. But a material that no object
			// uses would also lose its unsaved values
			if (m_IsQuiet && m_Next.empty() && m_Drawn.empty() && m_Materials.empty() && std::exchange(m_HasLoaded, false))
				Assets::RemoveUnused();
		}
		m_List.EndFrame();
	}

	void Previews::ReadMaterials(double time)
	{
		if (!m_IsQuiet || time < m_NextMaterials) return;
		m_NextMaterials = time + 1.0;
		m_Materials.clear();
		for (const std::string& path : Assets::GetChangedMaterials())
			m_Materials[path] = Assets::GetMaterialTexts()[path];
	}

	void Previews::MakeNext(double time)
	{
		const std::string id = m_Next;
		if (GetAssetKind(id) == AssetKind::Texture)
		{
			// Inside a model, which is loaded already (Chapter 72c). Only OpenGL has the pixels
			const auto texture = GetModelTexture(id);
			Image image;
			if (texture)
				image = { texture->GetWidth(), texture->GetHeight(), texture->ReadPixels() };
			m_Reading[id] = { GetStamp(id), std::async(std::launch::async, [image = std::move(image)]() mutable { image.Shrink(PictureSize); return image; }), true };
			return;
		}
		m_HasLoaded = true;
		if (m_Studio.Fill(id).empty() && m_Studio.Look(Angles.Get(id)))
			m_Drawn = id;
		else
			Show(id, GetStamp(id), {}, time);  // Again only after a change of the file
	}

	// =========================================================================
	// Threads and Files (Chapter 72c)
	// =========================================================================

	template <typename T>
	static bool IsReady(const std::future<T>& result)
	{
		return result.valid() && result.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
	}

	const FilesBehind* Previews::GetFiles(const std::string& id) const
	{
		const auto found = m_Files.find(id);
		return found != m_Files.end() ? &found->second : nullptr;
	}

	void Previews::Show(const std::string& id, const std::string& stamp, Image picture, double time)
	{
		std::shared_ptr<VizEngine::Texture> texture;
		if (!picture.IsEmpty())
		{
			picture.Flip();
			texture = std::make_shared<VizEngine::Texture>(picture.Pixels.data(), picture.Width, picture.Height);
		}
		m_List.Set(id, { texture, stamp, !texture, time });
		m_List.Shrink(s_MaxPictures, time);
	}

	void Previews::Keep(const std::string& id, const std::string& stamp, const Image& picture)
	{
		if (!Options.Keep || m_Folder.empty() || picture.IsEmpty()) return;
		std::erase_if(m_Writing, [](const std::future<void>& writing) { return IsReady(writing); });
		m_Writing.push_back(std::async(std::launch::async, WritePicture, GetPictureFile(m_Folder, id, stamp), picture));
	}

	// Finds out which files are behind the assets that somebody sees, and whether they have changed
	void Previews::CheckFiles(double time)
	{
		if (m_Checking.valid())
		{
			if (!IsReady(m_Checking)) return;
			m_Files = m_Checking.get();
			m_NextCheck = time + 1.0;
		}
		const std::vector<std::string>& ids = m_List.GetWanted();
		const bool hasNew = std::any_of(ids.begin(), ids.end(), [this](const std::string& id) { return !m_Files.contains(id); });
		if (!hasNew && (ids.empty() || time < m_NextCheck)) return;
		m_Checking = std::async(std::launch::async, [this, ids]
		{
			std::map<std::string, FilesBehind> files;
			for (const std::string& id : ids) files[id] = m_AssetFiles.Look(id);
			return files;
		});
	}

	// Gives the waiting assets to threads. The first one that needs OpenGL is left for MakeNext()
	void Previews::StartReading(double time)
	{
		m_Next.clear();
		const std::vector<std::string> waiting = m_List.GetWaiting();  // Set() changes the list
		for (const std::string& id : waiting)
		{
			if (id == m_Turned || m_Reading.contains(id)) continue;
			const AssetKind kind = GetAssetKind(id);
			const std::string stamp = GetStamp(id), file = GetFile(id);
			const fs::path kept = Options.Keep && !m_Folder.empty() ? GetPictureFile(m_Folder, id, stamp) : fs::path();
			std::error_code error;
			const bool isKept = !kept.empty() && fs::exists(kept, error);
			if (isKept || (id == file && (kind == AssetKind::Texture || kind == AssetKind::Sky)))
			{
				if (m_Reading.size() < s_MaxThreads)
					m_Reading[id] = { stamp, isKept ? std::async(std::launch::async, ReadPicture, kept)
						: std::async(std::launch::async, VizEngine::Image::Read, VizEngine::Paths::Resolve(file), PictureSize), !isKept };
			}
			else if (kind == AssetKind::Scene)
				m_List.Set(id, { nullptr, stamp, false, time });
			else if (m_Next.empty())
			{
				// The engine reads a new file up to half a second after us (Chapter 57)
				const auto age = fs::file_time_type::clock::now() - GetFiles(id)->Newest;
				if (age < std::chrono::seconds(0) || age > std::chrono::seconds(1))
					m_Next = id;
			}
		}
	}

	void Previews::FinishReading(double time)
	{
		for (auto i = m_Reading.begin(); i != m_Reading.end();)
		{
			auto& [id, reading] = *i;
			if (!IsReady(reading.Picture))
			{
				++i;
				continue;
			}
			Image picture = reading.Picture.get();
			if (reading.IsNew)
				Keep(id, reading.Stamp, picture);
			if (reading.IsNew || !picture.IsEmpty())  // A broken one from the folder is gone now, so we make it again
				Show(id, reading.Stamp, std::move(picture), time);
			i = m_Reading.erase(i);
		}
	}

	void Previews::DeleteAll()
	{
		ShrinkFolder(m_Folder, 0);
		m_List.Clear();
	}

	void Previews::TakeScene(const std::string& path, const VizEngine::Camera& camera)
	{
		if (!Options.Show) return;
		if (!m_SceneView)
			m_SceneView = &VizEngine::Engine::Get().AddView("Saved Scene", PictureSize, PictureSize);
		m_SceneView->ActiveCamera = camera;
		m_SavedScene = path;
	}

	void Previews::FinishScene(double time)
	{
		if (!m_SceneView || m_SceneView->ActiveCamera) return;  // The engine takes the camera when it draws
		if (const auto& picture = m_SceneView->Picture)
		{
			Image image{ picture->GetWidth(), picture->GetHeight(), picture->ReadPixels() };
			image.Flip();
			Keep(m_SavedScene, GetStamp(m_SavedScene), image);
			Show(m_SavedScene, GetStamp(m_SavedScene), std::move(image), time);
		}
		VizEngine::Engine::Get().RemoveView(*std::exchange(m_SceneView, nullptr));
		m_SavedScene.clear();
	}

	// =========================================================================
	// Turning
	// =========================================================================

	void Previews::StartTurning(const std::string& id, double time)
	{
		StopTurning(time);
		m_Drawn.clear();
		if (!m_Studio.Fill(id).empty()) return;
		m_HasLoaded = true;
		m_Turned = id;
		m_TurnedAngle = Angles.Get(id);
	}

	void Previews::Turn(float yaw, float pitch)
	{
		m_TurnedAngle.Yaw = std::remainder(m_TurnedAngle.Yaw + yaw, 360.0f);
		m_TurnedAngle.Pitch = std::clamp(m_TurnedAngle.Pitch + pitch, -85.0f, 85.0f);
	}

	void Previews::StopTurning(double time)
	{
		if (m_Turned.empty()) return;
		if (m_TurnedAngle != Angles.Get(m_Turned))
			Angles.Set(m_Turned, m_TurnedAngle);
		if (m_Drawn == m_Turned)
			Take(m_Turned, time);
		m_Turned.clear();
		m_Drawn.clear();
	}
}
