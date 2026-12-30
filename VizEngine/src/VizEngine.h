#pragma once

// =============================================================================
// VizEngine Public API
// =============================================================================
// This is the main header for VizEngine applications.
// Include this single header to access the entire public API.

// Core engine
#include "VizEngine/Application.h"
#include "VizEngine/Engine.h"
#include "VizEngine/Log.h"
#include "VizEngine/Core/CPUTimer.h"
#include "VizEngine/Core/GameClock.h"
#include "VizEngine/Core/Paths.h"
#include "VizEngine/Core/ProjectSettings.h"
#include "VizEngine/Core/Image.h"
#include "VizEngine/Core/Settings.h"

// Subsystems accessible to applications
#include "VizEngine/GUI/UIManager.h"
#include "VizEngine/GUI/Inspector.h"
#include "VizEngine/OpenGL/Renderer.h"
#include "VizEngine/OpenGL/Shader.h"
#include "VizEngine/OpenGL/Texture.h"
#include "VizEngine/OpenGL/Framebuffer.h"
#include "VizEngine/OpenGL/FullscreenQuad.h"
#include "VizEngine/OpenGL/CubemapUtils.h"
#include "VizEngine/Renderer/Sky.h"
#include "VizEngine/Renderer/SkyAtmosphere.h"
#include "VizEngine/Renderer/Skybox.h"
#include "VizEngine/Renderer/Bloom.h"

// Material System (Chapter 42)
#include "VizEngine/Renderer/MaterialParameter.h"
#include "VizEngine/Renderer/RenderMaterial.h"
#include "VizEngine/Renderer/PBRMaterial.h"
#include "VizEngine/Renderer/UnlitMaterial.h"
#include "VizEngine/Renderer/MaterialFactory.h"

// Scene Renderer Architecture (Chapter 43)
#include "VizEngine/Renderer/RenderPassData.h"
#include "VizEngine/Renderer/RenderPath.h"
#include "VizEngine/Renderer/RenderView.h"
#include "VizEngine/Renderer/SceneRenderer.h"

// Debug drawing (Chapter 61)
#include "VizEngine/Renderer/DebugDraw.h"
#include "VizEngine/Renderer/EntityShapes.h"

// Core types
#include "VizEngine/Core/Camera.h"
#include "VizEngine/Core/Transform.h"
#include "VizEngine/Core/Components.h"
#include "VizEngine/Core/ComponentRegistry.h"
#include "VizEngine/Core/Behaviour.h"
#include "VizEngine/Core/Messages.h"
#include "VizEngine/Core/Task.h"
#include "VizEngine/Core/ComponentFile.h"
#include "VizEngine/Core/Scene.h"
#include "VizEngine/Core/SceneFile.h"
#include "VizEngine/Core/SceneRuntime.h"
#include "VizEngine/Core/GameLibrary.h"
#include "VizEngine/Core/Prefab.h"
#include "VizEngine/Core/Bounds.h"
#include "VizEngine/Core/Mesh.h"
#include "VizEngine/Core/Light.h"
#include "VizEngine/Core/Input.h"
#include "VizEngine/Core/InputActions.h"

// Asset loading
#include "VizEngine/Core/Assets.h"
#include "VizEngine/Core/Model.h"
#include "VizEngine/Core/Material.h"

// Events (for event-driven applications)
#include "VizEngine/Events/Event.h"
#include "VizEngine/Events/ApplicationEvent.h"
#include "VizEngine/Events/KeyEvent.h"
#include "VizEngine/Events/MouseEvent.h"

// Not here: VizEngine/EntryPoint.h. It contains main(), and only a program needs that (Chapter 66d)
