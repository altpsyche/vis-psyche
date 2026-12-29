// VizEngine/src/VizEngine/OpenGL/Renderer.h
// Chapter 12: Renderer — draw calls, viewport, clear.
// Chapter 29: Shadow Mapping — viewport stack and polygon offset helpers added.
// Chapter 32: Depth and Stencil Testing — depth func, stencil test, face culling added.
// Chapter 33: Blending and Transparency — blending state management added.
// Chapter 35: Instancing — DrawInstanced for hardware-instanced geometry and depth clamping added.
// Chapter 39: HDR Pipeline — EnableDepthTest and DisableDepthTest added.
// Chapter 43: Scene Renderer — clearing all attachments with one color added.
// Chapter 45: Depth & Normal Prepass — ClearColor added.
// Chapter 46: Forward+ Rendering — Dispatch and IssueMemoryBarrier added.
// Chapter 50: Render Path Comparison — scissor test added.
// Chapter 71: Selecting in the Viewport — ClearNumbers added.

#pragma once

#include "Shader.h"
#include "VertexArray.h"
#include "VertexBuffer.h"
#include "IndexBuffer.h"
#include "VizEngine/Core.h"
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace VizEngine
{
    // What Draw() and DrawInstanced() have done (Chapter 71c)
    struct DrawCount
    {
        uint64_t Calls = 0;
        uint64_t Triangles = 0;

        DrawCount operator-(const DrawCount& other) const { return { Calls - other.Calls, Triangles - other.Triangles }; }
    };

    class VizEngine_API Renderer
    {
    public:
        void Clear(const float clearColor[4]);
        void ClearDepth();
        void ClearColor(const float clearColor[4]);  // Color only, keeps depth and stencil (Chapter 45)
        void ClearNumbers(uint32_t number);          // The color of a texture with whole numbers (Chapter 71)
        void SetViewport(int x, int y, int width, int height);
        void Draw(const VertexArray& va, const IndexBuffer& ib, const Shader& shader);

        // Shadow mapping helpers
        void EnablePolygonOffset(float factor, float units);
        void DisablePolygonOffset();
        void EnableDepthClamp();   // Chapter 35: Keep geometry outside the near and far planes
        void DisableDepthClamp();

        // Depth test control (for post-processing)
        void EnableDepthTest();
        void DisableDepthTest();

        // =====================================================================
        // Chapter 32: Depth & Stencil Testing
        // =====================================================================

        // Depth function control
        void SetDepthFunc(unsigned int func);  // GL_LESS, GL_LEQUAL, GL_ALWAYS, etc.
        void SetDepthMask(bool write);         // Enable/disable depth writing
        void SetColorMask(bool write);         // Enable/disable color writing

        // Stencil testing
        void EnableStencilTest();
        void DisableStencilTest();
        void SetStencilFunc(unsigned int func, int ref, unsigned int mask);
        void SetStencilOp(unsigned int sfail, unsigned int dpfail, unsigned int dppass);
        void SetStencilMask(unsigned int mask);
        void ClearStencil();

        // Face culling
        void EnableFaceCulling();
        void DisableFaceCulling();

        // =====================================================================
        // Chapter 33: Blending & Transparency
        // =====================================================================

        void EnableBlending();
        void DisableBlending();
        void SetBlendFunc(unsigned int src, unsigned int dst);

        // =====================================================================
        // Chapter 35: Instancing
        // =====================================================================

        void DrawInstanced(const VertexArray& va, const IndexBuffer& ib,
                           const Shader& shader, int instanceCount);

        // Chapter 67: Tools such as RenderDoc show everything between the two below this name
        void PushDebugGroup(const std::string& name);
        void PopDebugGroup();

        // Viewport stack for safe state management
        void PushViewport();
        void PopViewport();

        // =====================================================================
        // Chapter 46: Compute Shaders
        // =====================================================================

        // Run a compute shader with the given number of work groups
        void Dispatch(const Shader& shader, unsigned int groupsX, unsigned int groupsY, unsigned int groupsZ) const;
        // Make shader writes visible to later commands. GL_SHADER_STORAGE_BARRIER_BIT, etc.
        // (Not "MemoryBarrier": the Windows headers define a macro of that name)
        void IssueMemoryBarrier(unsigned int barriers) const;

        // =====================================================================
        // Chapter 50: Scissor Test
        // =====================================================================

        // Only pixels inside the rectangle change. Holds for every framebuffer, and for clears too
        void EnableScissorTest(int x, int y, int width, int height);
        void DisableScissorTest();

        // Since the start of the program. The cost of a pass is the difference between before and after it (Chapter 71c)
        const DrawCount& GetDrawn() const { return m_Drawn; }

    private:
        DrawCount m_Drawn;
        std::vector<std::array<int, 4>> m_ViewportStack;
    };
}
