// Editor/src/Core/History.cpp

#include "History.h"
#include "ComponentEditing.h"

#include <VizEngine/Core/Assets.h>
#include <VizEngine/Core/Prefab.h>

#include <spdlog/details/os.h>
#include <spdlog/fmt/fmt.h>

#include <algorithm>
#include <set>

namespace Editor
{
	using VizEngine::Assets;
	using VizEngine::ChangeKind;
	using VizEngine::SceneChange;

	// ----- Texts -----

	TextChange FindChange(const std::string& before, const std::string& after)
	{
		const size_t shorter = std::min(before.size(), after.size());
		size_t begin = 0, end = 0;  // How many letters are the same at both ends
		while (begin < shorter && before[begin] == after[begin]) begin++;
		while (end < shorter - begin && before[before.size() - 1 - end] == after[after.size() - 1 - end]) end++;
		return { begin, before.substr(begin, before.size() - begin - end), after.substr(begin, after.size() - begin - end) };
	}

	static void Undo(std::string& text, const TextChange& change) { text.replace(change.Begin, change.After.size(), change.Before); }
	static void Redo(std::string& text, const TextChange& change) { text.replace(change.Begin, change.Before.size(), change.After); }

	// ----- Names -----

	// All changes of one kind: which entities, and which values
	struct Group
	{
		std::set<std::pair<VizEngine::UUID, std::string>> Entities;
		std::set<std::string> Values;

		std::string GetWho() const
		{
			if (Entities.size() != 1)
			{
				// Sorted by IDs. Materials have none (Chapter 72g)
				const bool areMaterials = !Entities.empty() && Entities.rbegin()->first == VizEngine::UUID();
				return std::to_string(Entities.size()) + (areMaterials ? " materials" : " entities");
			}
			const std::string& name = Entities.begin()->second;
			return name.empty() ? "an entity" : name;
		}
	};

	static std::string DescribeValues(const Group& group)
	{
		const std::string who = group.GetWho();
		const std::string& first = *group.Values.begin();
		const std::string component = first.substr(0, first.find('.'));
		const bool isOneComponent = std::all_of(group.Values.begin(), group.Values.end(),
			[&](const std::string& value) { return value.substr(0, value.find('.')) == component; });

		if (first == "Camera") return "Camera of the scene";
		if (first == "Name.Value" && group.Values.size() == 1) return "Renamed " + who;
		if (component == "Transform" && isOneComponent)
		{
			if (group.Values.size() == 1 && first == "Transform.Rotation") return "Rotated " + who;
			if (group.Values.size() == 1 && first == "Transform.Scale") return "Scaled " + who;
			return "Moved " + who;
		}
		if (group.Values.size() == 1) return ToWords(first.substr(first.find('.') + 1)) + " of " + who;
		return (isOneComponent ? ToWords(component) : "Several values") + " of " + who;
	}

	std::string DescribeChanges(const std::vector<SceneChange>& changes)
	{
		std::map<ChangeKind, Group> groups;
		for (const SceneChange& change : changes)
		{
			groups[change.Kind].Entities.insert({ change.ID, change.Name });
			groups[change.Kind].Values.insert(change.Value);
		}

		// The first one that fits. A new group also moves entities, and deleting one also empties references to it
		if (groups.contains(ChangeKind::Unpacked)) return "Unpacked " + groups[ChangeKind::Unpacked].GetWho();
		if (groups.contains(ChangeKind::Added)) return "Created " + groups[ChangeKind::Added].GetWho();
		if (groups.contains(ChangeKind::Removed)) return "Deleted " + groups[ChangeKind::Removed].GetWho();
		if (groups.contains(ChangeKind::Moved)) return "Moved " + groups[ChangeKind::Moved].GetWho() + " in the tree";
		for (const ChangeKind kind : { ChangeKind::NewComponent, ChangeKind::LostComponent })
		{
			if (!groups.contains(kind)) continue;
			const Group& group = groups[kind];
			const bool isNew = kind == ChangeKind::NewComponent;
			if (group.Values == std::set<std::string>{ "Disabled" }) return (isNew ? "Switched off " : "Switched on ") + group.GetWho();
			const std::string what = group.Values.size() == 1 ? ToWords(*group.Values.begin()) : std::to_string(group.Values.size()) + " components";
			return (isNew ? "Added " + what + " to " : "Removed " + what + " from ") + group.GetWho();
		}
		return groups.contains(ChangeKind::Value) ? DescribeValues(groups[ChangeKind::Value]) : "Change";
	}

	static std::string DescribeFile(const std::string& path, bool isNew)
	{
		return (isNew ? "Saved " : "Applied to ") + path.substr(path.rfind('/') + 1);
	}

	static std::string GetTime()
	{
		const std::tm time = spdlog::details::os::localtime();
		return fmt::format("{:02}:{:02}", time.tm_hour, time.tm_min);
	}

	// ----- Steps -----

	void History::Clear(const std::string& text)
	{
		m_Steps.clear();
		m_Done = 0;
		m_Path = m_Runtime.GetScenePath();
		m_Text = m_Seen = text;
		m_Materials = Assets::GetMaterialTexts();
		m_Written.clear();
		m_Selection = {};
		m_IsRestoring = m_CanAdd = false;
	}

	void History::WillWrite(const std::string& path)
	{
		m_Written.try_emplace(path, VizEngine::ReadPrefabFile(path));
	}

	bool History::Look(const std::string& text, const Selection& selection, bool isAction, const std::string& name)
	{
		if (m_IsRestoring) return false;
		m_Path = m_Runtime.GetScenePath();  // Save As changes it
		const Selection before = std::exchange(m_Selection, selection);
		const std::string seen = std::exchange(m_Seen, text);

		HistoryStep step;
		for (const auto& [path, now] : Assets::GetMaterialTexts())
		{
			// A file that has just been loaded is no change
			std::string& known = m_Materials.try_emplace(path, now).first->second;
			if (known != now && isAction) step.Materials[path] = { known, now };
			known = now;
		}

		if (!isAction)
		{
			if (text == seen || !m_CanAdd) return false;
			HistoryStep& last = m_Steps.back();
			Undo(m_Text, last.Scene);
			last.Scene = FindChange(m_Text, text);
			m_Text = text;
			return false;
		}

		for (const auto& [path, old] : std::exchange(m_Written, {}))
		{
			if (const std::string now = VizEngine::ReadPrefabFile(path); now != old) step.Files[path] = { old, now };
		}
		if (text == seen && step.Materials.empty() && step.Files.empty()) return false;

		if (text != seen)
		{
			step.Scene = FindChange(m_Text, text);
			m_Text = text;
		}
		step.Name = name;
		if (name.empty() && !step.Files.empty())
			step.Name = DescribeFile(step.Files.begin()->first, step.Files.begin()->second.first.empty());
		else if (name.empty())
		{
			std::vector<SceneChange> changes = VizEngine::CompareScenes(seen, text, m_Runtime.GetScene());
			for (const auto& [path, texts] : step.Materials)
			{
				const std::vector<SceneChange> more = VizEngine::CompareMaterials(texts.first, texts.second);
				changes.insert(changes.end(), more.begin(), more.end());
			}
			step.Name = DescribeChanges(changes);
		}
		step.Time = GetTime();
		step.Before = before;
		step.After = selection;

		m_Steps.resize(m_Done);  // What was undone is gone now
		m_Steps.push_back(std::move(step));
		const size_t limit = static_cast<size_t>(std::max(Options.MaxSteps, 1));
		if (m_Steps.size() > limit)
			m_Steps.erase(m_Steps.begin(), m_Steps.end() - static_cast<std::ptrdiff_t>(limit));
		m_Done = m_Steps.size();
		m_CanAdd = true;
		return true;
	}

	void History::GoTo(size_t count)
	{
		count = std::min(count, m_Steps.size());
		if (count == m_Done || m_IsRestoring) return;

		std::set<std::string> materials;  // That get other values
		while (m_Done != count)
		{
			const bool isBack = count < m_Done;
			const HistoryStep& step = m_Steps[isBack ? --m_Done : m_Done++];
			if (isBack) Undo(m_Text, step.Scene);
			else Redo(m_Text, step.Scene);
			for (const auto& [path, texts] : step.Files)
			{
				if (isBack) VizEngine::RestorePrefabFile(path, texts.second, texts.first);
				else VizEngine::RestorePrefabFile(path, texts.first, texts.second);
			}
			for (const auto& [path, texts] : step.Materials)
			{
				m_Materials[path] = isBack ? texts.first : texts.second;
				materials.insert(path);
			}
			m_Selection = isBack ? step.Before : step.After;
		}

		// After the files, because a prefab that is loaded again has new materials
		for (const std::string& path : materials)
			Assets::ReadChangedMaterials(m_Materials[path]);
		m_Runtime.RestoreScene(m_Text, m_Runtime.GetScenePath());
		m_IsRestoring = true;
		m_CanAdd = false;
	}

	// Chapter 72d
	void History::Rename(const NewNames& names, const std::string& path)
	{
		const auto renameAll = [&](HistoryStep::Texts& texts)
		{
			for (auto& [file, both] : std::exchange(texts, {}))
				texts[GetNewName(file, names)] = { ReplaceNames(both.first, names), ReplaceNames(both.second, names) };
		};

		// A step knows only the piece that is different, and its place. With a longer name before it, the place is wrong.
		// So go back to the first text, and make each step again
		std::string old = m_Text;
		for (size_t i = m_Done; i-- > 0;) Undo(old, m_Steps[i].Scene);
		std::string before = ReplaceNames(old, names);
		if (m_Done == 0) m_Text = before;
		for (size_t i = 0; i < m_Steps.size(); i++)
		{
			HistoryStep& step = m_Steps[i];
			Redo(old, step.Scene);
			std::string after = ReplaceNames(old, names);
			step.Scene = FindChange(before, after);
			before = std::move(after);
			if (i + 1 == m_Done) m_Text = before;
			renameAll(step.Materials);
			renameAll(step.Files);
		}

		for (auto& [file, text] : std::exchange(m_Materials, {})) m_Materials[GetNewName(file, names)] = ReplaceNames(text, names);
		m_Path = path;
		m_Runtime.RestoreScene(ReplaceNames(m_Seen, names), path);
		m_IsRestoring = true;
		m_CanAdd = false;
	}

	void History::OnSceneRestored(const std::string& text, Selection& selection)
	{
		if (std::exchange(m_IsRestoring, false)) selection = m_Selection;
		m_Seen = text;
		for (const auto& [path, now] : Assets::GetMaterialTexts()) m_Materials[path] = now;
		m_CanAdd = false;
	}

	size_t History::GetBytes() const
	{
		size_t bytes = 0;
		for (const HistoryStep& step : m_Steps)
		{
			bytes += sizeof(step) + step.Name.size() + step.Scene.Before.size() + step.Scene.After.size();
			for (const auto* texts : { &step.Materials, &step.Files })
				for (const auto& [path, both] : *texts) bytes += path.size() + both.first.size() + both.second.size();
			bytes += (step.Before.GetCount() + step.After.GetCount()) * (sizeof(VizEngine::UUID) + sizeof(uint64_t));
		}
		return bytes;
	}

	void History::DescribeOptions(VizEngine::FieldFile& file)
	{
		file.AddGroup("History", Options)
			.Field("Steps", &HistoryOptions::MaxSteps, { 1.0f, 10000.0f }).Help("After more steps, the oldest one is forgotten")
			.Field("Newest First", &HistoryOptions::NewestFirst)
			.Field("Show Time", &HistoryOptions::ShowTime);
	}
}
