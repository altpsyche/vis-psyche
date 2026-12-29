// Editor/src/Core/LogHistory.cpp

#include "LogHistory.h"

#include <spdlog/details/os.h>
#include <spdlog/fmt/fmt.h>

#include <algorithm>
#include <chrono>
#include <sstream>
#include <unordered_map>

namespace Editor
{
	void LogHistory::sink_it_(const spdlog::details::log_msg& message)
	{
		LogLine line;
		line.Level = message.level;
		const std::tm time = spdlog::details::os::localtime(std::chrono::system_clock::to_time_t(message.time));
		line.Time = fmt::format("{:02}:{:02}:{:02}", time.tm_hour, time.tm_min, time.tm_sec);
		line.Logger = std::string(message.logger_name.data(), message.logger_name.size());

		std::istringstream text(std::string(message.payload.data(), message.payload.size()));
		while (std::getline(text, line.Text))
			m_Lines.push_back(line);
		RemoveOld();
		m_Version++;
	}

	// Make room, but not at the cost of a warning. A debug build writes thousands of small notes at its start
	void LogHistory::RemoveOld()
	{
		while (m_Lines.size() > m_Limit)
		{
			const auto note = std::find_if(m_Lines.begin(), m_Lines.end(),
				[](const LogLine& old) { return old.Level < spdlog::level::warn; });
			m_Lines.erase(note != m_Lines.end() ? note : m_Lines.begin());
		}
	}

	void LogHistory::SetLimit(size_t lines)
	{
		const std::lock_guard<std::mutex> lock(mutex_);
		if (lines == m_Limit) return;
		m_Limit = lines;
		RemoveOld();
		m_Version++;
	}

	void LogHistory::Read(std::deque<LogLine>& lines, uint64_t& version)
	{
		const std::lock_guard<std::mutex> lock(mutex_);
		if (version == m_Version) return;
		version = m_Version;
		lines = m_Lines;
	}

	void LogHistory::Clear()
	{
		const std::lock_guard<std::mutex> lock(mutex_);
		m_Lines.clear();
		m_Version++;
	}

	void LogHistory::Forget(const std::string& logger)
	{
		const std::lock_guard<std::mutex> lock(mutex_);
		std::erase_if(m_Lines, [&](const LogLine& line) { return line.Logger == logger; });
		m_Version++;
	}

	std::vector<CountedLine> MergeEqual(const std::vector<CountedLine>& lines)
	{
		// From the end, because the newest one of them stays
		std::vector<CountedLine> merged;
		std::unordered_map<std::string, size_t> known;
		for (auto line = lines.rbegin(); line != lines.rend(); ++line)
		{
			const auto [place, isNew] = known.try_emplace(line->Line->Logger + '\n' + line->Line->Text, merged.size());
			if (isNew)
				merged.push_back(*line);
			else
				merged[place->second].Count += line->Count;
		}
		std::reverse(merged.begin(), merged.end());
		return merged;
	}
}
