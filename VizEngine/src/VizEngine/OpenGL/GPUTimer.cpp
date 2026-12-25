// VizEngine/src/VizEngine/OpenGL/GPUTimer.cpp

#include "GPUTimer.h"

#include <glad/glad.h>

namespace VizEngine
{
	GPUTimer::~GPUTimer()
	{
		if (!m_Queries.empty())
			glDeleteQueries(static_cast<GLsizei>(m_Queries.size()), m_Queries.data());
	}

	void GPUTimer::Begin(const char* name)
	{
		// The same name as a group around the calls of the pass (Chapter 54)
		glPushDebugGroup(GL_DEBUG_SOURCE_APPLICATION, 0, -1, name);
		m_CurrentFrame.push_back({ name, WriteTimestamp(), 0 });
	}

	void GPUTimer::End()
	{
		m_CurrentFrame.back().EndQuery = WriteTimestamp();
		glPopDebugGroup();
	}

	unsigned int GPUTimer::WriteTimestamp()
	{
		if (m_FreeQueries.empty())
		{
			unsigned int query = 0;
			glGenQueries(1, &query);
			m_Queries.push_back(query);
			m_FreeQueries.push_back(query);
		}

		const unsigned int query = m_FreeQueries.back();
		m_FreeQueries.pop_back();

		// The GPU writes its clock into the query when it has finished everything before this command
		glQueryCounter(query, GL_TIMESTAMP);
		return query;
	}

	double GPUTimer::ReadTimestamp(unsigned int query)
	{
		GLuint64 nanoseconds = 0;
		glGetQueryObjectui64v(query, GL_QUERY_RESULT, &nanoseconds);
		m_FreeQueries.push_back(query);
		return static_cast<double>(nanoseconds) / 1.0e6;
	}

	void GPUTimer::EndFrame()
	{
		if (!m_CurrentFrame.empty())
			m_WaitingFrames.push_back(std::move(m_CurrentFrame));
		m_CurrentFrame.clear();

		while (!m_WaitingFrames.empty())
		{
			// When the last timestamp of a frame is there, so are the ones before it.
			// Reading a result that is not ready would stop the CPU until the GPU has caught up
			int ready = 0;
			glGetQueryObjectiv(m_WaitingFrames.front().back().EndQuery, GL_QUERY_RESULT_AVAILABLE, &ready);
			if (!ready) break;

			for (const Pass& pass : m_WaitingFrames.front())
			{
				const double begin = ReadTimestamp(pass.BeginQuery);
				const double end = ReadTimestamp(pass.EndQuery);
				AddTime(pass.Name, end - begin);
			}
			m_WaitingFrames.pop_front();
			m_FrameCount++;
		}

		// Single frames vary too much to read, so show an average
		const auto now = std::chrono::steady_clock::now();
		if (m_FrameCount > 0 && now - m_AverageStart >= std::chrono::milliseconds(500))
		{
			for (Time& time : m_Sums)
				time.Milliseconds /= m_FrameCount;

			m_Averages = std::move(m_Sums);
			m_Sums.clear();
			m_FrameCount = 0;
			m_AverageStart = now;
		}
	}

	void GPUTimer::AddTime(const std::string& name, double milliseconds)
	{
		for (Time& time : m_Sums)
		{
			if (time.Name == name)
			{
				time.Milliseconds += milliseconds;
				return;
			}
		}
		m_Sums.push_back({ name, milliseconds });
	}

	float GPUTimer::GetMilliseconds(const std::string& name) const
	{
		for (const Time& time : m_Averages)
		{
			if (time.Name == name)
				return static_cast<float>(time.Milliseconds);
		}
		return 0.0f;
	}

	float GPUTimer::GetTotalMilliseconds() const
	{
		double total = 0.0;
		for (const Time& time : m_Averages)
			total += time.Milliseconds;
		return static_cast<float>(total);
	}
}
