// VizEngine/src/VizEngine/Renderer/SelectionPass.cpp

#include "SelectionPass.h"
#include "IconPass.h"
#include "RenderView.h"
#include "VizEngine/Core/Camera.h"
#include "VizEngine/Core/Mesh.h"
#include "VizEngine/Core/Scene.h"
#include "VizEngine/OpenGL/Commons.h"
#include "VizEngine/OpenGL/Framebuffer.h"
#include "VizEngine/OpenGL/FullscreenQuad.h"
#include "VizEngine/OpenGL/Renderer.h"
#include "VizEngine/OpenGL/Shader.h"
#include "VizEngine/OpenGL/ShaderStorageBuffer.h"
#include "VizEngine/OpenGL/Texture.h"
#include "VizEngine/Log.h"

#include <glad/glad.h>
#include <algorithm>
#include <exception>
#include <string>
#include <utility>

namespace VizEngine
{
	// Must match entity_id.glsl: two numbers at the start, and two for each hit
	static constexpr size_t s_MaxHits = 1024;
	static constexpr size_t s_ListSize = (2 + 2 * s_MaxHits) * sizeof(uint32_t);

	SelectionPass::SelectionPass()
	{
		try
		{
			m_Shader = std::make_shared<Shader>("resources/shaders/entity_id.shader");
			m_InstancedShader = std::make_shared<Shader>("resources/shaders/entity_id_instanced.shader");
			m_OutlineShader = std::make_shared<Shader>("resources/shaders/selection_outline.shader");
		}
		catch (const std::exception& e)
		{
			VP_CORE_ERROR("SelectionPass: No outline, and nothing can be clicked: {}", e.what());
		}
	}

	bool PickTargets::Prepare(int width, int height)
	{
		if (Numbers && Numbers->GetWidth() == width && Numbers->GetHeight() == height) return Target->IsComplete();

		// Whole numbers. There is nothing between two of them, so a filter would make the texture unusable
		Numbers = std::make_shared<Texture>(width, height, GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_INT);
		Numbers->SetFilter(GL_NEAREST, GL_NEAREST);
		Numbers->SetName("Entity numbers");

		// The same format as the depth of the scene, or equal surfaces would have different values
		Depth = std::make_shared<Texture>(width, height, GL_DEPTH24_STENCIL8, GL_DEPTH_STENCIL, GL_UNSIGNED_INT_24_8);
		Depth->SetFilter(GL_NEAREST, GL_NEAREST);
		Depth->SetName("Entity numbers: depth");

		Target = std::make_shared<Framebuffer>(width, height);
		Target->AttachColorTexture(Numbers, 0);
		Target->AttachDepthStencilTexture(Depth);
		Target->SetName("Entity numbers");
		const bool isComplete = Target->IsComplete();
		Target->Unbind();
		if (!isComplete)
			VP_CORE_ERROR("SelectionPass: Framebuffer not complete!");
		return isComplete;
	}

	void SelectionPass::Begin(const Camera& camera, bool listAll)
	{
		for (Shader* shader : { m_Shader.get(), m_InstancedShader.get() })
		{
			shader->Bind();
			shader->SetMatrix4fv("u_View", camera.GetViewMatrix());
			shader->SetMatrix4fv("u_Projection", camera.GetProjectionMatrix());
			shader->SetBool("u_ListAll", listAll);
		}
	}

	void SelectionPass::Draw(const Scene& scene, entt::entity entity, uint32_t number, Renderer& renderer)
	{
		const entt::registry& registry = scene.GetRegistry();
		if (!registry.all_of<MeshRenderer>(entity) || registry.all_of<Inactive>(entity)) return;
		const auto& object = registry.get<MeshRenderer>(entity);
		if (!object.MeshPtr) return;
		object.MeshPtr->Bind();

		if (const auto* instances = registry.try_get<Instances>(entity))
		{
			m_InstancedShader->Bind();
			m_InstancedShader->SetInt("u_Number", static_cast<int>(number));
			renderer.DisableFaceCulling();
			renderer.DrawInstanced(object.MeshPtr->GetVertexArray(), object.MeshPtr->GetIndexBuffer(), *m_InstancedShader, instances->Count);
			return;
		}

		// Instances need none, because each one has its own matrix (Chapter 35)
		const auto* world = registry.try_get<WorldTransform>(entity);
		if (!world) return;

		// The same faces and fragments as in the main pass (Chapter 42c)
		const Material& surface = object.GetSurface();
		m_Shader->Bind();
		m_Shader->SetInt("u_Number", static_cast<int>(number));
		m_Shader->SetMatrix4fv("u_Model", world->Matrix);
		surface.BindAlpha(*m_Shader);
		surface.DoubleSided ? renderer.DisableFaceCulling() : renderer.EnableFaceCulling();
		renderer.Draw(object.MeshPtr->GetVertexArray(), object.MeshPtr->GetIndexBuffer(), *m_Shader);
	}

	void SelectionPass::DrawBranch(const RenderView& view, const Scene& scene, entt::entity entity, uint32_t number, Renderer& renderer)
	{
		if (!view.Hidden.contains(entity))  // Chapter 71c
			Draw(scene, entity, number, renderer);
		for (entt::entity child : scene.GetChildren(entity))
			DrawBranch(view, scene, child, number, renderer);
	}

	void SelectionPass::Pick(RenderView& view, const Scene& scene, const Camera& camera, Renderer& renderer, IconPass& icons)
	{
		if (!view.Question) return;
		PickArea area = *view.Question;
		view.Question.reset();

		// The mouse can be a bit outside of the picture
		const int left = std::clamp(area.X, 0, view.Width), bottom = std::clamp(area.Y, 0, view.Height);
		area.Width = area.All ? 1 : std::clamp(area.X + area.Width, 0, view.Width) - left;
		area.Height = area.All ? 1 : std::clamp(area.Y + area.Height, 0, view.Height) - bottom;
		area.X = left;
		area.Y = bottom;
		PickTargets& targets = view.Picking;
		if (!IsValid() || area.Width <= 0 || area.Height <= 0 || !targets.Prepare(view.Width, view.Height)) return;

		if (!targets.Buffer)
			targets.Buffer = std::make_shared<ShaderStorageBuffer>();
		if (area.All)
		{
			const uint32_t empty[2] = {};
			targets.Buffer->Reserve(s_ListSize);
			targets.Buffer->SetData(empty, sizeof(empty));
			targets.Buffer->Bind(2);
		}

		targets.Target->Bind();
		renderer.SetViewport(0, 0, view.Width, view.Height);
		renderer.EnableScissorTest(area.X, area.Y, area.Width, area.Height);  // Nobody asks about the other pixels
		renderer.ClearNumbers(entt::to_integral(entt::entity(entt::null)));
		renderer.ClearDepth();
		if (area.All)
			renderer.DisableDepthTest();

		Begin(camera, area.All);
		for (const std::vector<entt::entity>* objects : { &view.VisibleObjects, &view.VisibleInstances })
			for (entt::entity entity : *objects)
				if (!view.Locked.contains(entity))  // Chapter 71c
					Draw(scene, entity, entt::to_integral(entity), renderer);
		for (size_t i = 0; i < view.Icons.size(); i++)  // Chapter 71b
			if (!view.Locked.contains(view.Icons[i].Entity))
				icons.DrawNumber(view, i, entt::to_integral(view.Icons[i].Entity), area.All, camera, renderer);

		renderer.DisableFaceCulling();
		renderer.EnableDepthTest();
		renderer.DisableScissorTest();
		if (area.All)
		{
			renderer.IssueMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);
			targets.Buffer->Unbind(2);
		}
		else
			targets.Target->CopyNumbers(area.X, area.Y, area.Width, area.Height, *targets.Buffer);
		targets.Target->Unbind();
		targets.Waiting = area;
	}

	std::optional<PickAnswer> RenderView::TakeAnswer()
	{
		if (!Picking.Waiting) return {};
		PickAnswer answer{ *Picking.Waiting, {} };
		Picking.Waiting.reset();

		if (!answer.Area.All)
		{
			answer.Entities.resize(static_cast<size_t>(answer.Area.Width) * answer.Area.Height);
			Picking.Buffer->Read(answer.Entities.data(), answer.Entities.size() * sizeof(entt::entity));
			return answer;
		}

		struct Hit { entt::entity Entity; float Depth; };
		uint32_t count[2] = {};
		Picking.Buffer->Read(count, sizeof(count));
		std::vector<Hit> hits(std::min<size_t>(count[0], s_MaxHits));
		Picking.Buffer->Read(hits.data(), hits.size() * sizeof(Hit), sizeof(count));
		std::sort(hits.begin(), hits.end(), [](const Hit& a, const Hit& b) { return a.Depth < b.Depth; });
		for (const Hit& hit : hits)  // The front and the back of an object are two
			if (std::find(answer.Entities.begin(), answer.Entities.end(), hit.Entity) == answer.Entities.end())
				answer.Entities.push_back(hit.Entity);
		return answer;
	}

	// The color in the upper bits. The rest differs for each entity, so two of them have a line between them
	static uint32_t MakeMark(uint32_t color, uint32_t index)
	{
		return color << 24 | index;
	}

	bool SelectionPass::Mark(RenderView& view, const Scene& scene, const Camera& camera, Renderer& renderer, IconPass& icons)
	{
		// They can be gone since they were selected (Chapter 51)
		const auto isThere = [&](entt::entity entity) { return scene.GetRegistry().valid(entity); };
		if (!isThere(view.Pointed) && std::none_of(view.Selected.begin(), view.Selected.end(), isThere)) return false;
		if (!IsValid() || !view.Picking.Prepare(view.Width, view.Height)) return false;

		view.Picking.Target->Bind();
		renderer.SetViewport(0, 0, view.Width, view.Height);
		renderer.ClearNumbers(0);
		renderer.ClearDepth();
		renderer.SetDepthFunc(GL_LEQUAL);  // An entity below another selected one is drawn twice. The later mark counts

		Begin(camera, false);
		const auto mark = [&](entt::entity entity, uint32_t number)
		{
			if (!isThere(entity)) return;
			DrawBranch(view, scene, entity, number, renderer);
			for (size_t i = 0; i < view.Icons.size(); i++)  // Chapter 71b
			{
				const entt::entity owner = view.Icons[i].Entity;
				if (isThere(owner) && (owner == entity || scene.IsBelow(owner, entity)))
					icons.DrawNumber(view, i, number, false, camera, renderer);
			}
		};
		mark(view.Pointed, MakeMark(1, 0));
		for (uint32_t i = 0; i < view.Selected.size(); i++)
			mark(view.Selected[i], MakeMark(i + 1 == view.Selected.size() ? 3 : 2, i));

		renderer.SetDepthFunc(GL_LESS);
		renderer.DisableFaceCulling();
		view.Picking.Target->Unbind();
		return true;
	}

	void SelectionPass::DrawOutline(const RenderView& view, Renderer& renderer, FullscreenQuad& quad)
	{
		const std::pair<Texture*, int> inputs[] = { { view.Picking.Numbers.get(), TextureSlots::Custom0 },
			{ view.Picking.Depth.get(), TextureSlots::Custom1 }, { view.HDRDepth.get(), TextureSlots::Custom2 } };
		for (const auto& [texture, slot] : inputs)
			texture->Bind(slot);

		m_OutlineShader->Bind();
		const glm::vec4 colors[] = { Look.Pointed, Look.Others, Look.Main };  // 1, 2 and 3 in MakeMark()
		for (int i = 0; i < 3; i++)
			m_OutlineShader->SetVec4("u_Colors[" + std::to_string(i) + "]", colors[i]);
		m_OutlineShader->SetFloat("u_Width", glm::clamp(Look.Width, 1.0f, 8.0f));
		m_OutlineShader->SetFloat("u_HiddenOpacity", Look.HiddenOpacity);

		renderer.SetViewport(0, 0, view.Width, view.Height);
		renderer.DisableDepthTest();
		renderer.EnableBlending();
		renderer.SetBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		quad.Render();
		renderer.DisableBlending();
		renderer.EnableDepthTest();

		// All three are attachments of other passes
		for (const auto& [texture, slot] : inputs)
		{
			texture->Bind(slot);  // Unbind() works on the slot of the last Bind()
			texture->Unbind();
		}
	}
}
