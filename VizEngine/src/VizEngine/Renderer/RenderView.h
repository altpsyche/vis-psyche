// VizEngine/src/VizEngine/Renderer/RenderView.h
// Chapter 67: Views — everything that belongs to one picture: its camera, its size, its textures, its last frame.
// Chapter 71: Selecting in the Viewport — a list of selected entities, and questions about pixels.
// Chapter 71b: Viewport Helpers — lines, icons and a grid that only this picture shows.
// Chapter 71c: Hiding and Locking — entities that only this picture leaves out, and what it has drawn.
// Chapter 72b: Previews — can show another scene, in front of a plain color.

#pragma once

#include "VizEngine/Core.h"
#include "VizEngine/Core/Camera.h"
#include "VizEngine/OpenGL/GPUTimer.h"
#include "VizEngine/OpenGL/Renderer.h"
#include "Bloom.h"
#include "DeferredRenderPath.h"
#include "DepthNormalPrepass.h"
#include "ForwardPlusRenderPath.h"
#include "GridPass.h"
#include "IconPass.h"
#include "LineList.h"
#include "RenderPassData.h"
#include "SSAOEffect.h"
#include "SSREffect.h"
#include "SelectionPass.h"
#include <entt/entity/entity.hpp>
#include <entt/entity/sparse_set.hpp>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace VizEngine
{
	struct ExtraScene;

	/**
	 * One picture of a scene. SceneRenderer has the shaders and the settings, which are the same for
	 * all pictures. Here is what each of them needs for itself.
	 *
	 * The engine has one for the window. Engine::AddView() makes more, which end in a texture.
	 */
	struct VizEngine_API RenderView
	{
		RenderView(const std::string& name, int width, int height, bool isWindow);

		// The queries of the timer have one owner
		RenderView(const RenderView&) = delete;
		RenderView& operator=(const RenderView&) = delete;

		// =====================================================================
		// What the owner of the view decides
		// =====================================================================

		std::string Name;     // For tools such as RenderDoc
		bool IsWindow;        // False: the picture ends in the texture Picture

		// Can change at any time. The next frame makes new textures
		int Width;
		int Height;

		// Null: the active scene (Chapter 72b)
		ExtraScene* Source = nullptr;

		// Where we look from, in this frame only. Set it in each frame, or there is no new picture
		std::optional<Camera> ActiveCamera;

		std::optional<RenderPathType> Path;           // Instead of the one from the settings

		// Instead of the sky, which still gives its light (Chapter 72b)
		std::optional<glm::vec3> Backdrop;

		// These get an outline, together with everything below them (Chapter 71)
		std::vector<entt::entity> Selected;           // The last one is the main one
		entt::entity Pointed = entt::null;            // Below the mouse

		// Which entities are at these pixels? The next picture takes the question, and after it
		// TakeAnswer() has the answer, once (Chapter 71)
		std::optional<PickArea> Question;
		std::optional<PickAnswer> TakeAnswer();
		bool IsWaiting() const { return Question || Picking.Waiting; }

		/** The entities of the last question belong to another scene now. */
		void ForgetQuestion() { Question.reset(); Picking.Waiting.reset(); }

		// Keep testing against the view of this moment, while the camera moves on (Chapter 62)
		bool FreezeCulling = false;
		// Boxes of all objects: green in the list of the camera, red outside of it (Chapter 62)
		bool ShowObjectBoxes = false;

		/**
		 * Call it when the picture jumps to something else. Otherwise the next one reflects the old one (Chapter 65).
		 */
		void ForgetLastFrame() { LastFrame.IsValid = false; }

		// Helpers that no other picture shows (Chapter 71b)
		LineList Lines;                 // Engine::Run() empties it after each frame, like DebugDraw
		std::vector<ViewIcon> Icons;    // Stay until somebody changes them
		std::optional<GridLook> Grid;   // None: no grid

		// Only single entities count, so whoever hides a branch adds everything below it too (Chapter 71c)
		entt::sparse_set Hidden;        // Not in this picture. They still throw shadows and give light
		entt::sparse_set Locked;        // The answer to a question leaves them out, as if they were made of air

		// =====================================================================
		// What the renderer keeps here
		// =====================================================================

		// The finished picture. Null for the window
		std::shared_ptr<Texture> Picture;
		std::shared_ptr<Framebuffer> PictureTarget;

		// The lit scene, before the post-processing (Chapter 39)
		std::shared_ptr<Texture> HDRColor;
		std::shared_ptr<Texture> HDRDepth;
		std::shared_ptr<Framebuffer> HDRTarget;

		// Written again in each frame. Each pass makes its own when it needs them
		PrepassTargets Prepass;
		SSAOTargets SSAO;
		SSRTargets SSR;
		LightTiles Tiles;
		GBuffer Geometry;
		BloomTargets Glow;
		PickTargets Picking;  // Chapter 71

		// Where the lists of this view begin in the buffers of their passes (Chapter 71b)
		int FirstLine = 0;
		int FirstIcon = 0;

		// Must survive until the next frame
		SSRHistory LastFrame;
		glm::mat4 CullingView = glm::mat4(1.0f);      // View and projection of the camera. Frozen, it stays
		GPUTimer Timer;

		// The objects in the view, without instanced ones (Chapter 62). Made again in each frame
		std::vector<entt::entity> VisibleObjects;
		std::vector<entt::entity> VisibleInstances;   // The instanced ones, which nobody tests (Chapter 71c)
		DrawCount Drawn;                              // For this picture, without the shadow map

		/**
		 * Makes the textures for the size, if there are none yet. False if there is nothing to draw into.
		 */
		bool Prepare();

	private:
		bool m_IsComplete = false;
	};
}
