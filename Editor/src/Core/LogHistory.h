// Editor/src/Core/LogHistory.h
// Chapter 67b: The Editor Program — keeps the last messages of the log for the console.
// Chapter 67c: Preferences — equal lines become one, and the limit can change.
// Chapter 72j: Building the Code — forgets the lines of one source.

#pragma once

#include <spdlog/sinks/base_sink.h>

#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <vector>

namespace Editor
{
	struct LogLine
	{
		spdlog::level::level_enum Level = spdlog::level::info;
		std::string Time;    // Such as 14:05:59
		std::string Logger;  // Who has written it: the engine or the application
		std::string Text;    // One line. A message with several lines becomes several of these
	};

	// Chapter 67c
	struct CountedLine
	{
		const LogLine* Line = nullptr;
		int Count = 1;
	};

	/** Only the last one of equal lines, with their number. The time does not matter. */
	std::vector<CountedLine> MergeEqual(const std::vector<CountedLine>& lines);

	/**
	 * Give it to Log::Init(). Then it gets each message, also those from before there is a window.
	 * When it is full, warnings and errors stay longer than the rest.
	 */
	class LogHistory : public spdlog::sinks::base_sink<std::mutex>
	{
	public:
		static constexpr size_t MaxLines = 1000;  // Until somebody calls SetLimit()

		void SetLimit(size_t lines);  // Chapter 67c

		/**
		 * Copy the lines, if there is something new. The console can then log mistakes while it shows them.
		 * @param version What the last call has written there, or 0
		 */
		void Read(std::deque<LogLine>& lines, uint64_t& version);

		void Clear();
		void Forget(const std::string& logger);  // Chapter 72j

	protected:
		// spdlog calls both of them, and locks before
		void sink_it_(const spdlog::details::log_msg& message) override;
		void flush_() override {}

	private:
		void RemoveOld();

		std::deque<LogLine> m_Lines;
		size_t m_Limit = MaxLines;
		uint64_t m_Version = 1;  // Grows with each change
	};
}
