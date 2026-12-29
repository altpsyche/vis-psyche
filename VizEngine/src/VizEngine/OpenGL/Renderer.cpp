// VizEngine/src/VizEngine/OpenGL/Renderer.cpp

#include "Renderer.h"
#include "VizEngine/Log.h"
#include <glad/glad.h>

namespace VizEngine
{
    void Renderer::Clear(const float clearColor[4])
    {
        glClearColor(clearColor[0], clearColor[1], clearColor[2], clearColor[3]);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    }

    void Renderer::ClearDepth()
    {
        glClear(GL_DEPTH_BUFFER_BIT);
    }

    void Renderer::ClearColor(const float clearColor[4])
    {
        glClearColor(clearColor[0], clearColor[1], clearColor[2], clearColor[3]);
        glClear(GL_COLOR_BUFFER_BIT);
    }

    void Renderer::ClearNumbers(uint32_t number)
    {
        // glClearColor() has only floats, and those have no exact value for every large number
        const GLuint values[4] = { number, number, number, number };
        glClearBufferuiv(GL_COLOR, 0, values);
    }

    void Renderer::SetViewport(int x, int y, int width, int height)
    {
        glViewport(x, y, width, height);
    }

    void Renderer::Draw(const VertexArray& va, const IndexBuffer& ib, const Shader& shader)
    {
        shader.Bind();
        va.Bind();
        ib.Bind();
        glDrawElements(GL_TRIANGLES, ib.GetCount(), GL_UNSIGNED_INT, nullptr);
        m_Drawn.Calls++;
        m_Drawn.Triangles += ib.GetCount() / 3;
    }

    void Renderer::PushDebugGroup(const std::string& name)
    {
        glPushDebugGroup(GL_DEBUG_SOURCE_APPLICATION, 0, -1, name.c_str());
    }

    void Renderer::PopDebugGroup()
    {
        glPopDebugGroup();
    }

    void Renderer::PushViewport()
    {
        std::array<int, 4> viewport;
        glGetIntegerv(GL_VIEWPORT, viewport.data());
        m_ViewportStack.push_back(viewport);
    }

    void Renderer::PopViewport()
    {
        if (m_ViewportStack.empty())
        {
            VP_CORE_WARN("Renderer::PopViewport() called with empty stack");
            return;
        }

        auto& vp = m_ViewportStack.back();
        glViewport(vp[0], vp[1], vp[2], vp[3]);
        m_ViewportStack.pop_back();
    }

    void Renderer::EnablePolygonOffset(float factor, float units)
    {
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(factor, units);
    }

    void Renderer::DisablePolygonOffset()
    {
        glDisable(GL_POLYGON_OFFSET_FILL);
    }

    void Renderer::EnableDepthClamp()
    {
        glEnable(GL_DEPTH_CLAMP);
    }

    void Renderer::DisableDepthClamp()
    {
        glDisable(GL_DEPTH_CLAMP);
    }

    void Renderer::EnableDepthTest()
    {
        glEnable(GL_DEPTH_TEST);
    }

    void Renderer::DisableDepthTest()
    {
        glDisable(GL_DEPTH_TEST);
    }

    // =========================================================================
    // Chapter 32: Depth & Stencil Testing
    // =========================================================================

    void Renderer::SetDepthFunc(unsigned int func)
    {
        glDepthFunc(func);
    }

    void Renderer::SetDepthMask(bool write)
    {
        glDepthMask(write ? GL_TRUE : GL_FALSE);
    }

    void Renderer::SetColorMask(bool write)
    {
        const GLboolean w = write ? GL_TRUE : GL_FALSE;
        glColorMask(w, w, w, w);
    }

    void Renderer::EnableStencilTest()
    {
        glEnable(GL_STENCIL_TEST);
    }

    void Renderer::DisableStencilTest()
    {
        glDisable(GL_STENCIL_TEST);
    }

    void Renderer::SetStencilFunc(unsigned int func, int ref, unsigned int mask)
    {
        glStencilFunc(func, ref, mask);
    }

    void Renderer::SetStencilOp(unsigned int sfail, unsigned int dpfail, unsigned int dppass)
    {
        glStencilOp(sfail, dpfail, dppass);
    }

    void Renderer::SetStencilMask(unsigned int mask)
    {
        glStencilMask(mask);
    }

    void Renderer::ClearStencil()
    {
        glClear(GL_STENCIL_BUFFER_BIT);
    }

    void Renderer::EnableFaceCulling()
    {
        glEnable(GL_CULL_FACE);
    }

    void Renderer::DisableFaceCulling()
    {
        glDisable(GL_CULL_FACE);
    }

    // =========================================================================
    // Chapter 33: Blending & Transparency
    // =========================================================================

    void Renderer::EnableBlending()
    {
        glEnable(GL_BLEND);
    }

    void Renderer::DisableBlending()
    {
        glDisable(GL_BLEND);
    }

    void Renderer::SetBlendFunc(unsigned int src, unsigned int dst)
    {
        glBlendFunc(src, dst);
    }

    // =========================================================================
    // Chapter 35: Instancing
    // =========================================================================

    void Renderer::DrawInstanced(const VertexArray& va, const IndexBuffer& ib,
                                 const Shader& shader, int instanceCount)
    {
        shader.Bind();
        va.Bind();
        ib.Bind();

        glDrawElementsInstanced(GL_TRIANGLES, ib.GetCount(), GL_UNSIGNED_INT, nullptr, instanceCount);
        m_Drawn.Calls++;
        m_Drawn.Triangles += static_cast<uint64_t>(ib.GetCount() / 3) * instanceCount;
    }

    // =========================================================================
    // Chapter 46: Compute Shaders
    // =========================================================================

    void Renderer::Dispatch(const Shader& shader, unsigned int groupsX, unsigned int groupsY, unsigned int groupsZ) const
    {
        shader.Bind();
        glDispatchCompute(groupsX, groupsY, groupsZ);
    }

    void Renderer::IssueMemoryBarrier(unsigned int barriers) const
    {
        glMemoryBarrier(barriers);
    }

    // =========================================================================
    // Chapter 50: Scissor Test
    // =========================================================================

    void Renderer::EnableScissorTest(int x, int y, int width, int height)
    {
        glEnable(GL_SCISSOR_TEST);
        glScissor(x, y, width, height);
    }

    void Renderer::DisableScissorTest()
    {
        glDisable(GL_SCISSOR_TEST);
    }

}  // namespace VizEngine
