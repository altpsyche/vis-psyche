// VizEngine/src/VizEngine/OpenGL/VertexBufferLayout.h
// Chapter 9: Buffer Classes — typed vertex attribute layout descriptor (stride + element list).

#pragma once

#include <glad/glad.h>
#include <vector>
#include <type_traits>
#include "VizEngine/Core.h"
#include "VizEngine/Log.h"

namespace VizEngine
{
	struct VertexBufferElement
	{
		unsigned int type;
		unsigned int count;
		unsigned char normalised;

		static unsigned int GetSizeOfType(unsigned int type)
		{
			switch (type)
			{
			case GL_FLOAT: return 4;
			}
			return 0;
		}
	};

	class VizEngine_API VertexBufferLayout
	{
	public:
		VertexBufferLayout()
			: m_Stride(0) {}

		template<typename T>
		void Push(unsigned int count)
		{
			// LinkVertexBuffer() uses glVertexAttribPointer, which turns every attribute into floats
			static_assert(std::is_same<T, float>::value,
				"Unsupported type for VertexBufferLayout::Push");
		}

		inline const std::vector<VertexBufferElement>& GetElements() const { return m_Elements; }
		inline unsigned int GetStride() const { return m_Stride; }

	private:
		std::vector<VertexBufferElement> m_Elements;
		unsigned int m_Stride;
	};

	template<>
	inline void VertexBufferLayout::Push<float>(unsigned int count)
	{
		m_Elements.push_back({GL_FLOAT, count, GL_FALSE});
		m_Stride += count * VertexBufferElement::GetSizeOfType(GL_FLOAT);
	}
}