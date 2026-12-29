// VizEngine/src/VizEngine/Renderer/SceneState.h
// Chapter 72b: Previews — everything that belongs to one scene: its lights, its shadow map, its computed sky.

#pragma once

#include "VizEngine/Core.h"
#include "VizEngine/Core/Scene.h"
#include "VizEngine/OpenGL/GPUTimer.h"
#include "VizEngine/OpenGL/Renderer.h"
#include "LightManager.h"
#include "ShadowPass.h"
#include "SkyAtmosphere.h"
#include <entt/entity/entity.hpp>
#include <memory>
#include <string>
#include <vector>

namespace VizEngine
{
	/**
	 * What SceneRenderer keeps for one scene. RenderView does the same for one picture (Chapter 67).
	 * With only one for all scenes, the lights of the second scene would replace those of the first one,
	 * before the GPU has drawn it.
	 */
	struct VizEngine_API SceneState
	{
		SceneState() = default;
		SceneState(const SceneState&) = delete;
		SceneState& operator=(const SceneState&) = delete;

		LightManager Lights;
		ShadowTargets Shadow;
		std::unique_ptr<SkyAtmosphere> Atmosphere;  // Only for a scene that computes its sky

		// Of the last frame
		std::vector<entt::entity> ShadowCasters;    // In the box of the sun
		size_t ObjectCount = 0;
		DrawCount ShadowDrawn;
		bool IsUsingIBL = false;
		size_t EnvironmentCount = 0;                // Active ones

		GPUTimer Timer;                             // Shadows and the computed sky
	};

	/**
	 * A scene that the engine draws besides the active one, see Engine::AddScene(). No system and no behaviour
	 * runs in it. Its owner fills Contents, and a view of it shows them.
	 */
	struct VizEngine_API ExtraScene
	{
		explicit ExtraScene(const std::string& name) : Name(name) {}
		ExtraScene(const ExtraScene&) = delete;
		ExtraScene& operator=(const ExtraScene&) = delete;

		std::string Name;

		// It becomes empty when the library of the game is unloaded, because it can contain components of the game
		Scene Contents;

		SceneState State;
	};
}
