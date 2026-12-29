// Editor/src/Core/Previews.cpp

#include "Previews.h"

#include <VizEngine/Core/Assets.h>
#include <VizEngine/Core/Paths.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace Editor
{
	using VizEngine::Assets;

	static constexpr double s_Pause = 0.3;       // Seconds without mouse and keys
	static constexpr size_t s_MaxPictures = 300; // 0.35 MB each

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
			if (found == m_Entries.end() || found->second.Stamp != getStamp(id))
				m_Waiting.push_back(id);
		}
	}

	void PreviewList::Set(const std::string& id, Entry entry)
	{
		std::erase(m_Waiting, id);
		m_Entries[id] = std::move(entry);
	}

	void PreviewList::Shrink(size_t count)
	{
		while (m_Entries.size() > count)
			m_Entries.erase(std::min_element(m_Entries.begin(), m_Entries.end(),
				[](const auto& a, const auto& b) { return a.second.LastSeen < b.second.LastSeen; }));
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

	// =========================================================================
	// The Pictures
	// =========================================================================

	bool Previews::CanShow(AssetKind kind)
	{
		return kind == AssetKind::Model || kind == AssetKind::Prefab || kind == AssetKind::Mesh || kind == AssetKind::Material;
	}

	const VizEngine::Texture* Previews::Get(const std::string& id, double time)
	{
		if (!Options.Show) return nullptr;
		if (id == m_Turned && m_Studio.IsFilled() && m_Drawn == id)
			return m_Studio.GetPicture().get();
		const PreviewList::Entry* entry = m_List.Want(id, time);
		return entry ? entry->Picture.get() : nullptr;
	}

	bool Previews::IsFaulty(const std::string& id, double time)
	{
		const PreviewList::Entry* entry = Options.Show ? m_List.Want(id, time) : nullptr;
		return entry && entry->IsFaulty;
	}

	std::string Previews::GetStamp(const std::string& id) const
	{
		std::error_code error;
		const std::string file = GetFile(id);
		const auto time = std::filesystem::last_write_time(VizEngine::Paths::Resolve(file), error);
		const StudioAngle angle = id == m_Turned ? m_TurnedAngle : Angles.Get(id);
		std::string stamp = std::to_string(error ? 0 : time.time_since_epoch().count());
		for (const float value : { angle.Yaw, angle.Pitch, Options.Background.x, Options.Background.y, Options.Background.z })
			stamp += " " + std::to_string(value);
		const auto values = m_Materials.find(file);
		return values != m_Materials.end() ? stamp + values->second : stamp;
	}

	// The picture of the view belongs to the next asset soon, so this one gets a texture of its own
	void Previews::Take(const std::string& id, double time)
	{
		const auto& picture = m_Studio.GetPicture();
		if (!m_Studio.IsFilled() || !picture) return;
		const std::vector<unsigned char> pixels = picture->ReadPixels();
		m_List.Set(id, { std::make_shared<VizEngine::Texture>(pixels.data(), picture->GetWidth(), picture->GetHeight()), GetStamp(id), false, time });
		m_List.Shrink(s_MaxPictures);
	}

	void Previews::Update(double time, bool hasInput, bool canLoad)
	{
		if (hasInput)
		{
			// Somebody may see something else after this, or change a material
			m_LastInput = time;
			m_NextCheck = 0.0;
			m_List.ClearWaiting();
		}
		m_IsQuiet = canLoad && time - m_LastInput >= s_Pause;
		m_Studio.Background = Options.Background;

		if (!m_Turned.empty())
		{
			if (m_Studio.Look(m_TurnedAngle))
				m_Drawn = m_Turned;
			else
				StopTurning(time);  // The game was loaded again, and the studio is empty
		}
		else
		{
			if (!m_Drawn.empty())
				Take(std::exchange(m_Drawn, {}), time);
			if (m_IsQuiet)
				MakeNext(time);
			if (m_Drawn.empty())
				m_Studio.Clear();

			// Only the pictures needed them. Many models would fill the memory. But a material that no object
			// uses would also lose its unsaved values
			if (m_IsQuiet && m_List.GetWaiting().empty() && m_Drawn.empty() && m_Materials.empty() && std::exchange(m_HasLoaded, false))
				Assets::RemoveUnused();
		}
		m_List.EndFrame();
	}

	void Previews::MakeNext(double time)
	{
		if (m_List.GetWaiting().empty())
		{
			// Files change too
			if (time < m_NextCheck) return;
			m_NextCheck = time + 1.0;
			m_Materials.clear();
			for (const std::string& path : Assets::GetChangedMaterials())
				m_Materials[path] = Assets::GetMaterialTexts()[path];
			m_List.Check([this](const std::string& id) { return GetStamp(id); });
			if (m_List.GetWaiting().empty()) return;
		}

		const std::string id = m_List.GetWaiting().front();
		m_HasLoaded = true;
		if (m_Studio.Fill(id).empty() && m_Studio.Look(Angles.Get(id)))
			m_Drawn = id;
		else
			m_List.Set(id, { nullptr, GetStamp(id), true, time });  // Again only after a change of the file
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
