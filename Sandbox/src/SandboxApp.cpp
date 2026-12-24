// Sandbox/src/SandboxApp.cpp

#include <VizEngine.h>
#include <VizEngine/OpenGL/Commons.h>
#include <VizEngine/OpenGL/Texture3D.h>
#include <VizEngine/Renderer/SceneRenderer.h>
#include <VizEngine/Renderer/PostProcessPipeline.h>
#include <VizEngine/Renderer/ShadowPass.h>
#include <VizEngine/Renderer/DepthNormalPrepass.h>
#include <VizEngine/Renderer/SSAOEffect.h>
#include <VizEngine/Renderer/SSREffect.h>
#include <VizEngine/Renderer/RenderPath.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

class Sandbox : public VizEngine::Application
{
public:
	void OnCreate() override
	{
		// =========================================================================
		// Create Shared Meshes
		// =========================================================================
		m_PyramidMesh = std::shared_ptr<VizEngine::Mesh>(VizEngine::Mesh::CreatePyramid().release());
		m_CubeMesh = std::shared_ptr<VizEngine::Mesh>(VizEngine::Mesh::CreateCube().release());
		m_PlaneMesh = std::shared_ptr<VizEngine::Mesh>(VizEngine::Mesh::CreatePlane(20.0f, 5.0f).release());
		m_SphereMesh = std::shared_ptr<VizEngine::Mesh>(VizEngine::Mesh::CreateSphere(1.0f, 32).release());

		// =========================================================================
		// Load Texture Sets
		// =========================================================================
		// The maps of a set belong together: every bump is where its color is.
		// The last file of a set holds roughness in G, metalness in B and, for some sets, occlusion in R
		m_Marble = LoadTextureSet("AlphaBlendModeTest/glTF/MatBed_baseColor.jpg",
			"AlphaBlendModeTest/glTF/MatBed_normal.jpg",
			"AlphaBlendModeTest/glTF/MatBed_occlusionRoughnessMetallic.jpg");
		m_Damask = LoadTextureSet("ChairDamaskPurplegold/glTF/chair_damask_basecolor.jpg",
			"ChairDamaskPurplegold/glTF/chair_damask_normal.jpg",
			"ChairDamaskPurplegold/glTF/chair_damask_roughmetal.jpg");
		m_Damask.OcclusionTexture = nullptr;  // The red channel of this file is empty
		m_Wicker = LoadTextureSet("ClearcoatWicker/glTF/wicker_basecolor.png",
			"ClearcoatWicker/glTF/wicker_normal.png",
			"ClearcoatWicker/glTF/wicker_occlusion-rough-metal.png");
		m_Gold = LoadTextureSet("IridescentDishWithOlives/glTF/goldleaf_col.png",
			"IridescentDishWithOlives/glTF/goldleaf_nrm.png",
			"IridescentDishWithOlives/glTF/goldleaf_orm.png");
		m_Gold.OcclusionTexture = nullptr;  // Holds the shadows of the olives in that model

		// =========================================================================
		// Build Scene
		// =========================================================================
		// Add a ground plane
		auto& ground = m_Scene.Add(m_PlaneMesh, "Ground");
		ground.ObjectTransform.Position = glm::vec3(0.0f, -1.0f, 0.0f);
		ApplyMaterial(ground, m_Marble);
		ground.Roughness = 0.3f;  // Polished, so that it reflects the objects (Chapter 49)

		// Add a pyramid
		auto& pyramid = m_Scene.Add(m_PyramidMesh, "Pyramid");
		pyramid.ObjectTransform.Position = glm::vec3(-3.0f, -1.0f, 0.0f);
		pyramid.ObjectTransform.Scale = glm::vec3(2.0f, 4.0f, 2.0f);
		ApplyMaterial(pyramid, m_Damask);

		// Add a cube
		auto& cube = m_Scene.Add(m_CubeMesh, "Cube");
		cube.ObjectTransform.Position = glm::vec3(3.0f, 0.0f, 0.0f);
		cube.ObjectTransform.Scale = glm::vec3(2.0f);
		ApplyMaterial(cube, m_Wicker);

		// =========================================================================
		// Load glTF Model
		// =========================================================================
		auto duckModel = VizEngine::Model::LoadFromFile("assets/gltf-samples/Models/Duck/glTF-Binary/Duck.glb");
		if (duckModel)
		{
			VP_INFO("Duck model loaded: {} meshes", duckModel->GetMeshCount());

			// Store mesh and material properties for reuse (Add Duck button)
			if (duckModel->GetMeshCount() > 0)
			{
				m_DuckMesh = duckModel->GetMeshes()[0];
				m_DuckMaterial = duckModel->GetMaterialForMesh(0);
			}

			// Add initial duck to scene
			for (size_t i = 0; i < duckModel->GetMeshCount(); i++)
			{
				auto& duckObj = m_Scene.Add(duckModel->GetMeshes()[i], "Duck");
				duckObj.ObjectTransform.Position = glm::vec3(0.0f, -1.2f, 3.0f);  // Its lowest point is 0.2 above its origin
				duckObj.ObjectTransform.Scale = glm::vec3(0.02f);

				// Copy material properties from glTF
				ApplyMaterial(duckObj, duckModel->GetMaterialForMesh(i));
			}
		}
		else
		{
			VP_ERROR("Failed to load Duck model!");
		}

		// Add a water bottle, which uses every glTF material map
		auto bottleModel = VizEngine::Model::LoadFromFile("assets/gltf-samples/Models/WaterBottle/glTF-Binary/WaterBottle.glb");
		if (bottleModel && bottleModel->GetMeshCount() > 0)
		{
			auto& bottle = m_Scene.Add(bottleModel->GetMeshes()[0], "Water Bottle");
			bottle.ObjectTransform.Position = glm::vec3(1.5f, 0.042f, -5.0f);
			bottle.ObjectTransform.Scale = glm::vec3(8.0f);
			bottle.ObjectTransform.Rotation.y = glm::radians(-80.0f);  // Logo and display towards the camera
			ApplyMaterial(bottle, bottleModel->GetMaterialForMesh(0));
		}
		else
		{
			VP_ERROR("Failed to load Water Bottle model!");
		}

		// Add a sphere
		auto& sphere = m_Scene.Add(m_SphereMesh, "Sphere");
		sphere.ObjectTransform.Position = glm::vec3(-1.5f, 0.0f, -4.0f);
		ApplyMaterial(sphere, m_Gold);

		// Add a transparent glass pane
		auto& glass = m_Scene.Add(m_CubeMesh, "Glass Pane");
		glass.ObjectTransform.Position = glm::vec3(0.0f, 3.0f, -2.0f);
		glass.ObjectTransform.Scale = glm::vec3(4.0f, 4.0f, 0.1f);
		glass.Color = glm::vec4(0.3f, 0.6f, 0.9f, 0.4f);  // Blue tint, 40% opacity

		// One white pixel, so that only the color above is visible
		const unsigned char white[4] = { 255, 255, 255, 255 };
		glass.TexturePtr = std::make_shared<VizEngine::Texture>(white, 1, 1, 4);

		// =========================================================================
		// Lighting
		// =========================================================================
		m_Light.Direction = glm::vec3(-0.5f, -1.0f, 0.3f);
		m_Light.Ambient = glm::vec3(0.2f, 0.2f, 0.25f);
		m_Light.Diffuse = m_SunColor * m_SunIntensity;
		m_Light.Specular = glm::vec3(1.0f, 1.0f, 0.95f);

		// =========================================================================
		// Camera
		// =========================================================================
		m_Camera = VizEngine::Camera(45.0f, 800.0f / 800.0f, 0.1f, 100.0f);
		m_Camera.SetPosition(glm::vec3(0.0f, 6.0f, -15.0f));
		m_Camera.SetRotation(-0.3f, 0.0f);  // Look slightly down, in radians

		// =========================================================================
		// Load Assets
		// =========================================================================
		m_DefaultLitShader = std::make_shared<VizEngine::Shader>("resources/shaders/defaultlit.shader");
		m_InstancedShader = std::make_shared<VizEngine::Shader>("resources/shaders/instanced.shader");
		m_DefaultTexture = m_Marble.BaseColorTexture;

		// Assign default texture to basic objects (created before this point)
		for (size_t i = 0; i < m_Scene.Size(); i++)
		{
			if (!m_Scene[i].TexturePtr)
			{
				m_Scene[i].TexturePtr = m_DefaultTexture;
			}
		}

		// =========================================================================
		// Create Framebuffer for offscreen rendering
		// =========================================================================
		int fbWidth = 800;
		int fbHeight = 800;

		// Create color attachment (RGBA8)
		m_FramebufferColor = std::make_shared<VizEngine::Texture>(
			fbWidth, fbHeight,
			GL_RGBA8,           // Internal format
			GL_RGBA,            // Format
			GL_UNSIGNED_BYTE    // Data type
		);

		// Create depth-stencil attachment (depth + stencil for outlines)
		m_FramebufferDepth = std::make_shared<VizEngine::Texture>(
			fbWidth, fbHeight,
			GL_DEPTH24_STENCIL8,    // Internal format: 24-bit depth + 8-bit stencil
			GL_DEPTH_STENCIL,       // Format
			GL_UNSIGNED_INT_24_8    // Data type: packed 24+8
		);

		// Create framebuffer and attach textures
		m_Framebuffer = std::make_shared<VizEngine::Framebuffer>(fbWidth, fbHeight);
		m_Framebuffer->AttachColorTexture(m_FramebufferColor, 0);
		m_Framebuffer->AttachDepthStencilTexture(m_FramebufferDepth);

		// Verify framebuffer is complete
		if (!m_Framebuffer->IsComplete())
		{
			VP_ERROR("Framebuffer is not complete!");
			m_Framebuffer.reset();
			m_ShowFramebufferTexture = false;
		}
		else
		{
			VP_INFO("Framebuffer created successfully: {}x{}", fbWidth, fbHeight);
		}

		// =========================================================================
		// Create Skybox from HDRI
		// =========================================================================
		VP_INFO("Loading environment HDRI...");

		// Load HDR equirectangular map
		auto environmentHDRI = std::make_shared<VizEngine::Texture>(
			"resources/textures/environments/qwantani_dusk_2_puresky_2k.hdr",
			true  // isHDR
		);

		// Convert to cubemap (one-time operation)
		int cubemapResolution = 512;  // 512x512 per face
		m_SkyboxCubemap = VizEngine::CubemapUtils::EquirectangularToCubemap(
			environmentHDRI,
			cubemapResolution
		);

		// Release the original HDRI (12.6 MB of GPU memory for a 2K image)
		// The cubemap now contains all the data we need
		environmentHDRI.reset();

		if (!m_SkyboxCubemap)
		{
			VP_ERROR("Failed to create skybox cubemap - disabling skybox/IBL");
			m_ShowSkybox = false;
			m_UseIBL = false;
		}
		else
		{
			m_Skybox = std::make_unique<VizEngine::Skybox>(m_SkyboxCubemap);
			VP_INFO("Skybox ready!");
		}

		// =========================================================================
		// Generate IBL Maps (one-time cost at startup)
		// =========================================================================
		if (m_UseIBL)
		{
			auto iblStart = std::chrono::high_resolution_clock::now();

			m_IrradianceMap = VizEngine::CubemapUtils::GenerateIrradianceMap(m_SkyboxCubemap, 32);
			m_PrefilteredMap = VizEngine::CubemapUtils::GeneratePrefilteredMap(m_SkyboxCubemap, 512);
			m_BRDFLut = VizEngine::CubemapUtils::GenerateBRDFLUT(512);

			auto iblEnd = std::chrono::high_resolution_clock::now();
			auto iblDuration = std::chrono::duration_cast<std::chrono::milliseconds>(iblEnd - iblStart);

			if (m_IrradianceMap && m_PrefilteredMap && m_BRDFLut)
			{
				VP_INFO("IBL maps generated in {}ms", iblDuration.count());
			}
			else
			{
				VP_ERROR("Failed to generate IBL maps - IBL disabled");
				m_UseIBL = false;
			}
		}

		// =========================================================================
		// Material System Setup (Chapter 42)
		// =========================================================================
		m_PBRMaterial = std::make_shared<VizEngine::PBRMaterial>(m_DefaultLitShader, "Scene PBR Material");

		// Textures that are the same for every object
		m_PBRMaterial->SetIrradianceMap(m_IrradianceMap);
		m_PBRMaterial->SetPrefilteredMap(m_PrefilteredMap);
		m_PBRMaterial->SetBRDFLUT(m_BRDFLut);

		// =========================================================================
		// Create Scene Renderer (Chapter 43)
		// =========================================================================
		m_SceneRenderer = std::make_unique<VizEngine::SceneRenderer>(m_WindowWidth, m_WindowHeight);

		// Wire up external resources
		m_SceneRenderer->SetDefaultLitShader(m_DefaultLitShader);
		m_SceneRenderer->SetPBRMaterial(m_PBRMaterial);
		m_SceneRenderer->SetIBLMaps(m_IrradianceMap, m_PrefilteredMap, m_BRDFLut);
		m_SceneRenderer->SetUseIBL(m_UseIBL);
		m_SceneRenderer->SetIBLIntensity(m_IBLIntensity);
		m_SceneRenderer->SetDirectionalLight(m_Light);
		for (int i = 0; i < 4; ++i)
		{
			VizEngine::PointLight pl;
			pl.Position = m_PBRLightPositions[i];
			pl.Diffuse  = m_PBRLightColors[i];
			m_SceneRenderer->AddPointLight(pl);
		}
		m_SceneRenderer->SetSkybox(m_Skybox.get());
		m_SceneRenderer->SetShowSkybox(m_ShowSkybox);
		m_SceneRenderer->SetClearColor(m_ClearColor);

		// Outline settings
		auto outlineShader = std::make_shared<VizEngine::Shader>("resources/shaders/outline.shader");
		m_SceneRenderer->SetOutlineShader(outlineShader);
		m_SceneRenderer->SetEnableOutlines(m_EnableOutlines);
		m_SceneRenderer->SetOutlineColor(m_OutlineColor);
		m_SceneRenderer->SetOutlineScale(m_OutlineScale);
		m_SceneRenderer->SetSelectedObject(m_SelectedObject);
		m_SceneRenderer->SetInstancedShader(m_InstancedShader);

		// Color grading LUT (Chapter 41)
		if (auto* postProcess = m_SceneRenderer->GetPostProcess())
			postProcess->SetColorGradingLUT(CreateTealOrangeLUT());

		VP_INFO("Scene Renderer initialized: {}", m_SceneRenderer->GetRenderPathName());

		// =========================================================================
		// Chapter 35: Instancing Demo Setup
		// =========================================================================
		SetupInstancingDemo();
	}

	void OnUpdate(float deltaTime) override
	{
		// =========================================================================
		// Engine Stats
		// =========================================================================
		m_FrameCount++;
		m_FpsUpdateTimer += deltaTime;
		if (m_FpsUpdateTimer >= 0.5f)  // Update every 0.5 seconds
		{
			m_CurrentFPS = 1.0f / deltaTime;
			m_FpsUpdateTimer = 0.0f;
		}

		// =========================================================================
		// Camera Controller
		// =========================================================================
		float speed = m_MoveSpeed * deltaTime;
		if (VizEngine::Input::IsKeyHeld(VizEngine::KeyCode::LeftShift))
			speed *= m_SprintMultiplier;

		// WASD movement
		if (VizEngine::Input::IsKeyHeld(VizEngine::KeyCode::W)) m_Camera.MoveForward(speed);
		if (VizEngine::Input::IsKeyHeld(VizEngine::KeyCode::S)) m_Camera.MoveForward(-speed);
		if (VizEngine::Input::IsKeyHeld(VizEngine::KeyCode::A)) m_Camera.MoveRight(-speed);
		if (VizEngine::Input::IsKeyHeld(VizEngine::KeyCode::D)) m_Camera.MoveRight(speed);
		if (VizEngine::Input::IsKeyHeld(VizEngine::KeyCode::E)) m_Camera.MoveUp(speed);
		if (VizEngine::Input::IsKeyHeld(VizEngine::KeyCode::Q)) m_Camera.MoveUp(-speed);

		// Mouse look (hold right mouse button)
		if (VizEngine::Input::IsMouseButtonHeld(VizEngine::MouseCode::Right))
		{
			glm::vec2 delta = VizEngine::Input::GetMouseDelta();
			float yaw = m_Camera.GetYaw() - delta.x * m_LookSensitivity;
			float pitch = m_Camera.GetPitch() - delta.y * m_LookSensitivity;
			pitch = glm::clamp(pitch, -1.5f, 1.5f);
			m_Camera.SetRotation(pitch, yaw);
		}

		// Scroll zoom
		float scroll = VizEngine::Input::GetScrollDelta();
		if (scroll != 0.0f)
		{
			float fov = m_Camera.GetFOV() - scroll * 2.0f;
			m_Camera.SetFOV(glm::clamp(fov, 10.0f, 90.0f));
		}

		// =========================================================================
		// Object Rotation
		// =========================================================================
		for (auto& obj : m_Scene)
		{
			if (obj.Name == "Ground" || obj.Name == "Glass Pane") continue;
			obj.ObjectTransform.Rotation.y += m_RotationSpeed * deltaTime;
		}

		// =========================================================================
		// Sync settings to SceneRenderer (in case ImGui changed them)
		// =========================================================================
		if (m_SceneRenderer)
		{
			m_SceneRenderer->SetUseIBL(m_UseIBL);
			m_SceneRenderer->SetIBLIntensity(m_IBLIntensity);
			m_SceneRenderer->SetShowSkybox(m_ShowSkybox);
			m_SceneRenderer->SetClearColor(m_ClearColor);
			m_SceneRenderer->SetLowerHemisphereColor(m_LowerHemisphereColor);
			m_SceneRenderer->SetLowerHemisphereIntensity(m_LowerHemisphereIntensity);
			m_SceneRenderer->SetEnableOutlines(m_EnableOutlines);
			m_SceneRenderer->SetOutlineColor(m_OutlineColor);
			m_SceneRenderer->SetOutlineScale(m_OutlineScale);
			m_SceneRenderer->SetSelectedObject(m_SelectedObject);
		}

		// =========================================================================
		// Sync the instancing controls to the scene object
		// =========================================================================
		if (m_InstancedSceneIndex >= 0 && m_InstancedSceneIndex < static_cast<int>(m_Scene.Size()))
		{
			auto& instancedObj = m_Scene[static_cast<size_t>(m_InstancedSceneIndex)];
			instancedObj.Active = m_ShowInstancingDemo;
			instancedObj.Color = glm::vec4(m_InstanceColor, 1.0f);
		}
	}

	void OnRender() override
	{
		auto& engine = VizEngine::Engine::Get();
		auto& renderer = engine.GetRenderer();

		// A minimized window has no area, so there is nothing to draw
		if (m_WindowWidth <= 0 || m_WindowHeight <= 0) return;

		// =========================================================================
		// Main Rendering Pipeline (Chapter 43: SceneRenderer)
		// =========================================================================
		if (m_SceneRenderer)
		{
			m_SceneRenderer->Render(m_Scene, m_Camera, renderer);
		}

		// =========================================================================
		// Offscreen Preview Framebuffer (F2)
		// =========================================================================
		if (m_Framebuffer && m_ShowFramebufferTexture && m_PBRMaterial)
		{
			float windowAspect = static_cast<float>(m_WindowWidth) / static_cast<float>(m_WindowHeight);
			m_Camera.SetAspectRatio(1.0f);

			m_Framebuffer->Bind();
			renderer.SetViewport(0, 0, m_Framebuffer->GetWidth(), m_Framebuffer->GetHeight());
			renderer.Clear(m_ClearColor);

			// Set per-frame uniforms directly on shader (post-processing clobbers texture state)
			auto shader = m_PBRMaterial->GetShader();
			shader->Bind();
			shader->SetMatrix4fv("u_View", m_Camera.GetViewMatrix());
			shader->SetMatrix4fv("u_Projection", m_Camera.GetProjectionMatrix());
			shader->SetFloat("u_IBLIntensity", m_UseIBL ? m_IBLIntensity : 0.0f);

			auto drawObjects = [&](bool transparent)
			{
				for (auto& obj : m_Scene)
				{
					if (!obj.Active || !obj.MeshPtr) continue;
					if (obj.InstanceCount > 0) continue; // Instanced objects use a different shader
					if ((obj.Color.a < 1.0f) != transparent) continue;

					// Set PBR properties + rebind textures via material
					m_PBRMaterial->SetAlbedo(glm::vec3(obj.Color));
					m_PBRMaterial->SetAlpha(obj.Color.a);
					m_PBRMaterial->SetMetallic(obj.Metallic);
					m_PBRMaterial->SetRoughness(obj.Roughness);
					m_PBRMaterial->SetAO(1.0f);

					if (obj.TexturePtr)
						m_PBRMaterial->SetAlbedoTexture(obj.TexturePtr);
					else
						m_PBRMaterial->SetAlbedoTexture(nullptr);

					m_PBRMaterial->SetNormalTexture(obj.NormalTexturePtr);
					m_PBRMaterial->SetMetallicRoughnessTexture(obj.MetallicRoughnessTexturePtr);
					m_PBRMaterial->SetAOTexture(obj.OcclusionTexturePtr);
					m_PBRMaterial->SetEmissiveTexture(obj.EmissiveTexturePtr);
					m_PBRMaterial->SetEmissiveFactor(obj.EmissiveFactor);

					m_PBRMaterial->Bind();

					glm::mat4 model = obj.ObjectTransform.GetModelMatrix();
					glm::mat3 normalMatrix = glm::transpose(glm::inverse(glm::mat3(model)));
					shader->SetMatrix4fv("u_Model", model);
					shader->SetMatrix3fv("u_NormalMatrix", normalMatrix);

					obj.MeshPtr->Bind();
					renderer.Draw(obj.MeshPtr->GetVertexArray(), obj.MeshPtr->GetIndexBuffer(), *shader);
				}
			};

			// Same order as SceneRenderer: opaque, skybox, transparent (not sorted, this is only a preview)
			drawObjects(false);

			if (m_ShowSkybox && m_Skybox)
				m_Skybox->Render(m_Camera);

			renderer.EnableBlending();
			renderer.SetBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
			renderer.SetDepthMask(false);
			renderer.EnableFaceCulling();
			drawObjects(true);
			renderer.DisableFaceCulling();
			renderer.SetDepthMask(true);
			renderer.DisableBlending();

			m_Framebuffer->Unbind();

			m_Camera.SetAspectRatio(windowAspect);
			renderer.SetViewport(0, 0, m_WindowWidth, m_WindowHeight);
		}
	}

	void OnImGuiRender() override
	{
		auto& engine = VizEngine::Engine::Get();
		auto& uiManager = engine.GetUIManager();
		auto* postProcess = m_SceneRenderer ? m_SceneRenderer->GetPostProcess() : nullptr;

		// =========================================================================
		// Engine Stats Panel (toggle with F1)
		// =========================================================================
		if (m_ShowEngineStats)
		{
			uiManager.StartWindow("Engine Stats");

			uiManager.Text("FPS: %.1f", m_CurrentFPS);
			uiManager.Text("Delta: %.2f ms", engine.GetDeltaTime() * 1000.0f);
			uiManager.Text("Frame: %llu", static_cast<unsigned long long>(m_FrameCount));
			uiManager.Separator();
			uiManager.Text("Window: %d x %d", m_WindowWidth, m_WindowHeight);
			uiManager.Text("Render Path: %s", m_SceneRenderer ? m_SceneRenderer->GetRenderPathName() : "None");
			uiManager.Separator();
			uiManager.Text("Press F1 to toggle");

			uiManager.EndWindow();
		}

		// =========================================================================
		// Framebuffer Texture Preview (toggle with F2)
		// =========================================================================
		if (m_ShowFramebufferTexture)
		{
			uiManager.StartFixedWindow("Offscreen Render", 360.0f, 420.0f);

			if (m_FramebufferColor && m_Framebuffer)
			{
				// Image() takes the texture ID and the display size
				unsigned int texID = m_FramebufferColor->GetID();

				// Display at fixed size (framebuffer is 800x800, preview is 320x320)
				float displaySize = 320.0f;
				uiManager.Image(
					reinterpret_cast<void*>(static_cast<uintptr_t>(texID)),
					displaySize,
					displaySize  // 1:1 aspect for square framebuffer
				);

				uiManager.Separator();
				uiManager.Text("Framebuffer: %dx%d", m_Framebuffer->GetWidth(), m_Framebuffer->GetHeight());
			}

			uiManager.Checkbox("Show Preview", &m_ShowFramebufferTexture);
			uiManager.EndWindow();
		}

		// =========================================================================
		// Shadow Map Preview (toggle with F3)
		// =========================================================================
		if (m_ShowShadowMap && m_SceneRenderer)
		{
			uiManager.StartFixedWindow("Shadow Map Debug", 360.0f, 420.0f);

			auto* shadowPass = m_SceneRenderer->GetShadowPass();
			if (shadowPass && shadowPass->IsValid())
			{
				unsigned int shadowTexID = shadowPass->GetShadowMap()->GetID();
				float displaySize = 320.0f;
				uiManager.Image(
					reinterpret_cast<void*>(static_cast<uintptr_t>(shadowTexID)),
					displaySize,
					displaySize
				);

				uiManager.Separator();
				uiManager.Text("Shadow Map: %dx%d", shadowPass->GetResolution(), shadowPass->GetResolution());
			}
			else
			{
				uiManager.Text("Shadow map not available");
			}
			uiManager.Checkbox("Show Shadow Map", &m_ShowShadowMap);

			uiManager.EndWindow();
		}

		// =========================================================================
		// Scene Objects Panel
		// =========================================================================
		uiManager.StartWindow("Scene Objects");

		uiManager.Text("Objects (%zu)", m_Scene.Size());
		uiManager.Separator();

		for (size_t i = 0; i < m_Scene.Size(); i++)
		{
			bool isSelected = (m_SelectedObject == static_cast<int>(i));
			if (uiManager.Selectable(m_Scene[i].Name.c_str(), isSelected))
			{
				m_SelectedObject = static_cast<int>(i);
			}
		}

		uiManager.Separator();

		// Edit selected object
		if (m_SelectedObject >= 0 && m_SelectedObject < static_cast<int>(m_Scene.Size()))
		{
			auto& obj = m_Scene[static_cast<size_t>(m_SelectedObject)];

			uiManager.Text("Selected: %s", obj.Name.c_str());
			uiManager.Checkbox("Active", &obj.Active);

			uiManager.Separator();
			uiManager.Text("Transform");
			uiManager.DragFloat3("Position", &obj.ObjectTransform.Position.x, 0.1f);

			glm::vec3 rotDegrees = obj.ObjectTransform.GetRotationDegrees();
			if (uiManager.DragFloat3("Rotation", &rotDegrees.x, 1.0f))
			{
				obj.ObjectTransform.SetRotationDegrees(rotDegrees);
			}

			uiManager.DragFloat3("Scale", &obj.ObjectTransform.Scale.x, 0.01f, 0.001f, 10.0f);

			uiManager.Separator();
			uiManager.Text("Material");
			uiManager.ColorEdit4("Color", &obj.Color.x);
			uiManager.SliderFloat("Roughness", &obj.Roughness, 0.05f, 1.0f);
			uiManager.SliderFloat("Metallic", &obj.Metallic, 0.0f, 1.0f);
			uiManager.DragFloat3("Emissive", &obj.EmissiveFactor.x, 0.05f, 0.0f, 100.0f);

			uiManager.Separator();
			if (uiManager.Button("Delete Object"))
			{
				m_Scene.Remove(static_cast<size_t>(m_SelectedObject));

				// Objects after the removed one moved down by one, so keep our stored index on the same object
				if (m_InstancedSceneIndex == m_SelectedObject)
					m_InstancedSceneIndex = -1;
				else if (m_InstancedSceneIndex > m_SelectedObject)
					m_InstancedSceneIndex--;

				m_SelectedObject = std::min(m_SelectedObject, static_cast<int>(m_Scene.Size()) - 1);
				if (m_SelectedObject < 0) m_SelectedObject = 0;
			}
		}

		uiManager.Separator();

		// Add new objects
		if (uiManager.Button("Add Pyramid"))
		{
			auto& newObj = m_Scene.Add(m_PyramidMesh, "Pyramid " + std::to_string(m_NextObjectID++));
			newObj.ObjectTransform.Scale = glm::vec3(2.0f, 4.0f, 2.0f);
			ApplyMaterial(newObj, m_Damask);
		}
		uiManager.SameLine();
		if (uiManager.Button("Add Cube"))
		{
			auto& newObj = m_Scene.Add(m_CubeMesh, "Cube " + std::to_string(m_NextObjectID++));
			newObj.ObjectTransform.Scale = glm::vec3(2.0f);
			ApplyMaterial(newObj, m_Wicker);
		}
		if (m_DuckMesh)
		{
			uiManager.SameLine();
			if (uiManager.Button("Add Duck"))
			{
				auto& newObj = m_Scene.Add(m_DuckMesh, "Duck " + std::to_string(m_NextObjectID++));
				newObj.ObjectTransform.Scale = glm::vec3(0.02f);
				ApplyMaterial(newObj, m_DuckMaterial);
			}
		}
		uiManager.SameLine();
		if (uiManager.Button("Add Sphere"))
		{
			auto& newObj = m_Scene.Add(m_SphereMesh, "Sphere " + std::to_string(m_NextObjectID++));
			newObj.Color = glm::vec4(0.8f, 0.2f, 0.2f, 1.0f);
			newObj.Metallic = 0.5f;
			newObj.Roughness = 0.3f;
		}

		uiManager.EndWindow();

		// =========================================================================
		// Lighting Panel
		// =========================================================================
		uiManager.StartWindow("Lighting");

		uiManager.Text("Directional Light");
		if (uiManager.DragFloat3("Direction", &m_Light.Direction.x, 0.01f, -1.0f, 1.0f))
			m_SceneRenderer->SetDirectionalLight(m_Light);
		bool sunChanged = uiManager.SliderFloat("Sun Intensity", &m_SunIntensity, 0.0f, 20.0f);
		sunChanged |= uiManager.ColorEdit3("Dir Color", &m_SunColor.x);
		if (sunChanged)
		{
			m_Light.Diffuse = m_SunColor * m_SunIntensity;
			m_SceneRenderer->SetDirectionalLight(m_Light);
		}
		uiManager.Separator();
		uiManager.Text("Point Lights (4x + %d small)", m_SmallLightCount);

		auto rebuildPointLights = [&]()
		{
			m_SceneRenderer->ClearPointLights();
			for (int i = 0; i < 4; ++i)
			{
				VizEngine::PointLight pl;
				pl.Position = m_PBRLightPositions[i];
				pl.Diffuse  = m_PBRLightColors[i];
				m_SceneRenderer->AddPointLight(pl);
			}

			// Chapter 46: many small lights spread over the ground in a spiral
			for (int i = 0; i < m_SmallLightCount; ++i)
			{
				const float t = (i + 0.5f) / static_cast<float>(m_SmallLightCount);
				const float angle = i * 2.39996f;  // Golden angle: even spacing
				const float radius = 12.0f * std::sqrt(t);

				VizEngine::PointLight pl;
				pl.Position = glm::vec3(radius * std::cos(angle), -0.5f, radius * std::sin(angle));
				pl.Diffuse  = 2.0f * (0.5f + 0.5f * glm::cos(glm::vec3(0.0f, 2.1f, 4.2f) + i * 1.7f));
				pl.Range    = m_SmallLightRange;
				m_SceneRenderer->AddPointLight(pl);
			}
		};

		if (uiManager.SliderFloat("Intensity", &m_PBRLightIntensity, 0.0f, 100.0f))
		{
			for (int i = 0; i < 4; ++i)
				m_PBRLightColors[i] = m_PBRLightColor * m_PBRLightIntensity;
			rebuildPointLights();
		}
		if (uiManager.ColorEdit3("Point Color", &m_PBRLightColor.x))
		{
			for (int i = 0; i < 4; ++i)
				m_PBRLightColors[i] = m_PBRLightColor * m_PBRLightIntensity;
			rebuildPointLights();
		}

		bool smallLightsChanged = uiManager.SliderInt("Small Lights", &m_SmallLightCount, 0, 1024);
		smallLightsChanged |= uiManager.SliderFloat("Small Light Range", &m_SmallLightRange, 0.5f, 10.0f);
		if (smallLightsChanged)
			rebuildPointLights();
		uiManager.EndWindow();

		// =========================================================================
		// Scene Controls Panel
		// =========================================================================
		uiManager.StartWindow("Scene Controls");

		uiManager.Text("Background");
		uiManager.ColorEdit4("Clear Color", m_ClearColor);
		uiManager.Separator();

		uiManager.Text("Animation");
		uiManager.SliderFloat("Rotation Speed", &m_RotationSpeed, 0.0f, 5.0f);
		uiManager.Separator();

		uiManager.Text("Camera");
		glm::vec3 camPos = m_Camera.GetPosition();
		if (uiManager.DragFloat3("Camera Pos", &camPos.x, 0.1f))
		{
			m_Camera.SetPosition(camPos);
		}

		uiManager.EndWindow();

		// =========================================================================
		// Skybox Panel (toggle skybox with F4)
		// =========================================================================
		uiManager.StartWindow("Skybox");
		uiManager.Checkbox("Show Skybox", &m_ShowSkybox);

		if (m_SkyboxCubemap)
		{
			uiManager.Text("Cubemap: %dx%d per face", m_SkyboxCubemap->GetWidth(), m_SkyboxCubemap->GetHeight());
		}
		else
		{
			uiManager.Text("Cubemap: Not loaded");
		}

		uiManager.EndWindow();

		// =========================================================================
		// IBL Panel
		// =========================================================================
		uiManager.StartWindow("IBL");
		uiManager.Checkbox("Use IBL", &m_UseIBL);
		uiManager.SliderFloat("IBL Intensity", &m_IBLIntensity, 0.0f, 2.0f);

		if (m_IrradianceMap && m_PrefilteredMap && m_BRDFLut)
		{
			uiManager.Text("Irradiance: 32x32 cubemap");
			uiManager.Text("Prefiltered: 512x512 cubemap (5 mips)");
			uiManager.Text("BRDF LUT: 512x512 RG texture");
		}
		else
		{
			uiManager.Text("IBL maps not generated!");
		}

		uiManager.Separator();
		uiManager.Text("Lower Hemisphere");
		uiManager.ColorEdit3("Ground Color", &m_LowerHemisphereColor.x);
		uiManager.SliderFloat("Ground Intensity", &m_LowerHemisphereIntensity, 0.0f, 1.0f);

		uiManager.EndWindow();

		// =========================================================================
		// HDR & Tone Mapping Panel
		// =========================================================================
		uiManager.StartWindow("HDR & Tone Mapping");

		if (postProcess)
		{
			int toneMode = postProcess->GetToneMappingMode();
			float exposure = postProcess->GetExposure();
			float gamma = postProcess->GetGamma();
			float whitePoint = postProcess->GetWhitePoint();

			const char* toneMappingModes[] = {
				"Reinhard", "Reinhard Extended", "Exposure", "ACES Filmic", "Uncharted 2"
			};
			if (uiManager.Combo("Tone Mapping", &toneMode, toneMappingModes, 5))
				postProcess->SetToneMappingMode(toneMode);

			if (toneMode != 0)
			{
				if (uiManager.SliderFloat("Exposure", &exposure, 0.1f, 5.0f))
					postProcess->SetExposure(exposure);
				uiManager.Text("(%.2f f-stops)", std::log2(exposure));
			}

			if (toneMode == 1)
			{
				if (uiManager.SliderFloat("White Point", &whitePoint, 1.0f, 20.0f))
					postProcess->SetWhitePoint(whitePoint);
			}

			if (uiManager.SliderFloat("Gamma", &gamma, 1.8f, 2.6f))
				postProcess->SetGamma(gamma);
		}

		uiManager.Separator();

		if (m_SceneRenderer)
		{
			auto hdrFB = m_SceneRenderer->GetHDRFramebuffer();
			if (hdrFB)
			{
				uiManager.Text("HDR Buffer: %dx%d RGB16F", hdrFB->GetWidth(), hdrFB->GetHeight());
				uiManager.Text("Memory: ~%.2f MB",
					(hdrFB->GetWidth() * hdrFB->GetHeight() * 6) / (1024.0f * 1024.0f));
			}
		}

		uiManager.EndWindow();

		// =========================================================================
		// Post-Processing Panel
		// =========================================================================
		uiManager.StartWindow("Post-Processing");

		if (postProcess)
		{
			if (uiManager.CollapsingHeader("Bloom"))
			{
				bool enableBloom = postProcess->GetEnableBloom();
				float threshold = postProcess->GetBloomThreshold();
				float knee = postProcess->GetBloomKnee();
				float intensity = postProcess->GetBloomIntensity();
				int blurPasses = postProcess->GetBloomBlurPasses();

				if (uiManager.Checkbox("Enable Bloom", &enableBloom))
					postProcess->SetEnableBloom(enableBloom);
				if (uiManager.SliderFloat("Threshold", &threshold, 0.0f, 5.0f))
					postProcess->SetBloomThreshold(threshold);
				if (uiManager.SliderFloat("Knee", &knee, 0.0f, 1.0f))
					postProcess->SetBloomKnee(knee);
				if (uiManager.SliderFloat("Intensity", &intensity, 0.0f, 0.2f))
					postProcess->SetBloomIntensity(intensity);
				if (uiManager.SliderInt("Blur Passes", &blurPasses, 1, 10))
					postProcess->SetBloomBlurPasses(blurPasses);
			}

			if (uiManager.CollapsingHeader("Color Grading"))
			{
				bool enableCG = postProcess->GetEnableColorGrading();
				float lutContrib = postProcess->GetLUTContribution();
				float saturation = postProcess->GetSaturation();
				float contrast = postProcess->GetContrast();
				float brightness = postProcess->GetBrightness();

				if (uiManager.Checkbox("Enable Color Grading", &enableCG))
					postProcess->SetEnableColorGrading(enableCG);
				if (uiManager.SliderFloat("LUT Contribution", &lutContrib, 0.0f, 1.0f))
					postProcess->SetLUTContribution(lutContrib);
				uiManager.Separator();
				uiManager.Text("Parametric Controls");
				if (uiManager.SliderFloat("Saturation", &saturation, 0.0f, 2.0f))
					postProcess->SetSaturation(saturation);
				if (uiManager.SliderFloat("Contrast", &contrast, 0.5f, 2.0f))
					postProcess->SetContrast(contrast);
				if (uiManager.SliderFloat("Brightness", &brightness, -0.5f, 0.5f))
					postProcess->SetBrightness(brightness);
			}
		}

		uiManager.EndWindow();

		// =========================================================================
		// OpenGL Essentials Panel
		// =========================================================================
		uiManager.StartWindow("OpenGL Essentials");

		if (uiManager.CollapsingHeader("Stencil Outlines (Ch 32)"))
		{
			uiManager.Checkbox("Enable Outlines", &m_EnableOutlines);
			uiManager.ColorEdit4("Outline Color", &m_OutlineColor.x);
			uiManager.SliderFloat("Outline Scale", &m_OutlineScale, 1.01f, 1.3f);
			uiManager.Text("Outline drawn on: %s",
				(m_SelectedObject >= 0 && m_SelectedObject < static_cast<int>(m_Scene.Size()))
					? m_Scene[static_cast<size_t>(m_SelectedObject)].Name.c_str()
					: "None");
			uiManager.Text("Toggle: F5");
		}

		if (uiManager.CollapsingHeader("Transparency (Ch 33)"))
		{
			uiManager.Text("Set alpha < 1.0 via Color in Scene Objects.");
			uiManager.Text("Transparent objects are sorted back-to-front.");
		}

		if (uiManager.CollapsingHeader("Normal Mapping (Ch 34)"))
		{
			if (uiManager.Checkbox("Enable Normal Maps", &m_EnableNormalMaps))
			{
				// The renderer draws what the scene says, so change the scene
				for (auto& obj : m_Scene)
				{
					for (const auto* material : { &m_Marble, &m_Damask, &m_Wicker, &m_Gold })
					{
						if (obj.TexturePtr == material->BaseColorTexture)
							obj.NormalTexturePtr = m_EnableNormalMaps ? material->NormalTexture : nullptr;
					}
				}
			}
		}

		// No section after the instanced object was deleted
		if (m_InstancedSceneIndex >= 0 && uiManager.CollapsingHeader("Instancing (Ch 35)"))
		{
			uiManager.Checkbox("Show Instancing Demo", &m_ShowInstancingDemo);
			uiManager.ColorEdit3("Instance Color", &m_InstanceColor.x);
			if (m_ShowInstancingDemo)
			{
				uiManager.Text("Instances: %d cubes", m_InstanceCount);
				uiManager.Text("Drawn in 1 draw call");
			}
		}

		uiManager.EndWindow();

		// =========================================================================
		// Depth & Normal Prepass Panel (Chapter 45)
		// =========================================================================
		if (m_SceneRenderer)
		{
			uiManager.StartWindow("Depth Prepass");
			bool enablePrepass = m_SceneRenderer->GetEnableDepthPrepass();
			if (uiManager.Checkbox("Enable Depth Prepass", &enablePrepass))
				m_SceneRenderer->SetEnableDepthPrepass(enablePrepass);

			auto* prepass = m_SceneRenderer->GetDepthPrepass();
			const bool pathNeedsPrepass = m_SceneRenderer->GetRenderPathType() == VizEngine::RenderPathType::ForwardPlus;
			if (pathNeedsPrepass)
				uiManager.Text("Always on: Forward+ needs it");
			const bool pathHasGBuffer = m_SceneRenderer->GetRenderPathType() == VizEngine::RenderPathType::Deferred;
			if (pathHasGBuffer)
				uiManager.Text("Not used: Deferred has a G-buffer");
			const bool ssaoNeedsPrepass = m_SceneRenderer->GetEnableSSAO() && !pathHasGBuffer;
			if (ssaoNeedsPrepass && !pathNeedsPrepass)
				uiManager.Text("On: SSAO needs it");
			const bool ssrNeedsPrepass = m_SceneRenderer->GetEnableSSR() && m_UseIBL && !pathHasGBuffer;
			if (ssrNeedsPrepass && !pathNeedsPrepass)
				uiManager.Text("On: SSR needs it");
			if (((enablePrepass && !pathHasGBuffer) || pathNeedsPrepass || ssaoNeedsPrepass || ssrNeedsPrepass) && prepass && prepass->IsValid())
			{
				auto normals = prepass->GetNormalTexture();
				float aspect = static_cast<float>(normals->GetWidth()) / static_cast<float>(normals->GetHeight());
				uiManager.Image(
					reinterpret_cast<void*>(static_cast<uintptr_t>(normals->GetID())),
					320.0f, 320.0f / aspect
				);
				uiManager.Text("World normals (negative components show black)");
			}
			uiManager.EndWindow();
		}

		// =========================================================================
		// Ambient Occlusion Panel (Chapter 48)
		// =========================================================================
		if (m_SceneRenderer && m_SceneRenderer->GetSSAO())
		{
			auto* ssao = m_SceneRenderer->GetSSAO();
			uiManager.StartWindow("SSAO");

			bool enableSSAO = m_SceneRenderer->GetEnableSSAO();
			if (uiManager.Checkbox("Enable SSAO", &enableSSAO))
				m_SceneRenderer->SetEnableSSAO(enableSSAO);

			float radius = ssao->GetRadius();
			float bias = ssao->GetBias();
			float power = ssao->GetPower();
			int samples = ssao->GetSampleCount();
			bool blur = ssao->GetEnableBlur();

			if (uiManager.SliderFloat("Radius", &radius, 0.1f, 5.0f))
				ssao->SetRadius(radius);
			if (uiManager.SliderFloat("Bias", &bias, 0.0f, 0.2f))
				ssao->SetBias(bias);
			if (uiManager.SliderFloat("Power", &power, 0.5f, 4.0f))
				ssao->SetPower(power);
			if (uiManager.SliderInt("Samples", &samples, 1, VizEngine::SSAOEffect::MaxSamples))
				ssao->SetSampleCount(samples);
			if (uiManager.Checkbox("Blur", &blur))
				ssao->SetEnableBlur(blur);

			if (enableSSAO && ssao->IsValid())
			{
				auto occlusion = ssao->GetTexture();
				float aspect = static_cast<float>(occlusion->GetWidth()) / static_cast<float>(occlusion->GetHeight());
				uiManager.Image(
					reinterpret_cast<void*>(static_cast<uintptr_t>(occlusion->GetID())),
					320.0f, 320.0f / aspect
				);
				uiManager.Text("Red: open, black: occluded (one channel)");
			}
			uiManager.EndWindow();
		}

		// =========================================================================
		// Screen-Space Reflections Panel (Chapter 49)
		// =========================================================================
		if (m_SceneRenderer && m_SceneRenderer->GetSSR())
		{
			auto* ssr = m_SceneRenderer->GetSSR();
			uiManager.StartWindow("SSR");

			bool enableSSR = m_SceneRenderer->GetEnableSSR();
			if (uiManager.Checkbox("Enable SSR", &enableSSR))
				m_SceneRenderer->SetEnableSSR(enableSSR);

			int steps = ssr->GetStepCount();
			float maxDistance = ssr->GetMaxDistance();
			float thickness = ssr->GetThickness();

			if (uiManager.SliderInt("Steps", &steps, 8, 256))
				ssr->SetStepCount(steps);
			if (uiManager.SliderFloat("Max Distance", &maxDistance, 1.0f, 50.0f))
				ssr->SetMaxDistance(maxDistance);
			if (uiManager.SliderFloat("Thickness", &thickness, 0.01f, 2.0f))
				ssr->SetThickness(thickness);

			if (!m_UseIBL)
			{
				uiManager.Text("Off: SSR replaces a part of the IBL");
			}
			else if (enableSSR && ssr->IsValid())
			{
				auto reflections = ssr->GetTexture();
				float aspect = static_cast<float>(reflections->GetWidth()) / static_cast<float>(reflections->GetHeight());
				uiManager.Image(
					reinterpret_cast<void*>(static_cast<uintptr_t>(reflections->GetID())),
					320.0f, 320.0f / aspect
				);
				uiManager.Text("What a mirror at each pixel would show");
			}
			uiManager.EndWindow();
		}

		// =========================================================================
		// Render Path Debug (Chapter 43), path selection (Chapter 46)
		// =========================================================================
		if (m_SceneRenderer)
		{
			uiManager.StartWindow("Render Path");
			const char* const paths[] = { "Forward", "Forward+", "Deferred" };
			int path = static_cast<int>(m_SceneRenderer->GetRenderPathType());
			if (uiManager.Combo("Path", &path, paths, 3))
				m_SceneRenderer->SetRenderPath(static_cast<VizEngine::RenderPathType>(path));
			uiManager.EndWindow();

			m_SceneRenderer->OnImGuiDebug();
		}
	}

	void OnEvent(VizEngine::Event& e) override
	{
		VizEngine::EventDispatcher dispatcher(e);

		// Handle window resize - update camera and track dimensions
		dispatcher.Dispatch<VizEngine::WindowResizeEvent>(
			[this](VizEngine::WindowResizeEvent& event) {
				m_WindowWidth = event.GetWidth();
				m_WindowHeight = event.GetHeight();

				if (m_WindowWidth > 0 && m_WindowHeight > 0)
				{
					float aspect = static_cast<float>(m_WindowWidth)
					             / static_cast<float>(m_WindowHeight);
					m_Camera.SetAspectRatio(aspect);

					// Delegate resize to SceneRenderer
					if (m_SceneRenderer)
						m_SceneRenderer->OnResize(m_WindowWidth, m_WindowHeight);
				}
				return false;  // Don't consume, allow propagation
			}
		);

		// Hotkeys
		dispatcher.Dispatch<VizEngine::KeyPressedEvent>(
			[this](VizEngine::KeyPressedEvent& event) {
				if (event.GetKeyCode() == VizEngine::KeyCode::F1 && !event.IsRepeat())
				{
					m_ShowEngineStats = !m_ShowEngineStats;
					VP_INFO("Engine Stats: {}", m_ShowEngineStats ? "ON" : "OFF");
					return true;  // Consumed
				}
				// F2 toggles Framebuffer Preview
				if (event.GetKeyCode() == VizEngine::KeyCode::F2 && !event.IsRepeat())
				{
					m_ShowFramebufferTexture = !m_ShowFramebufferTexture;
					VP_INFO("Framebuffer Preview: {}", m_ShowFramebufferTexture ? "ON" : "OFF");
					return true;  // Consumed
				}
				// F3 toggles Shadow Map Preview
				if (event.GetKeyCode() == VizEngine::KeyCode::F3 && !event.IsRepeat())
				{
					m_ShowShadowMap = !m_ShowShadowMap;
					VP_INFO("Shadow Map Preview: {}", m_ShowShadowMap ? "ON" : "OFF");
					return true;  // Consumed
				}
				// F4 toggles Skybox
				if (event.GetKeyCode() == VizEngine::KeyCode::F4 && !event.IsRepeat())
				{
					m_ShowSkybox = !m_ShowSkybox;
					VP_INFO("Skybox: {}", m_ShowSkybox ? "ON" : "OFF");
					return true;  // Consumed
				}
				// F5 toggles Stencil Outlines
				if (event.GetKeyCode() == VizEngine::KeyCode::F5 && !event.IsRepeat())
				{
					m_EnableOutlines = !m_EnableOutlines;
					VP_INFO("Stencil Outlines: {}", m_EnableOutlines ? "ON" : "OFF");
					return true;  // Consumed
				}
				return false;
			}
		);
	}

	void OnDestroy() override
	{
		// RAII handles cleanup
	}

private:
	// =========================================================================
	// Helpers
	// =========================================================================
	// Load a set of maps from the glTF sample models
	static VizEngine::Material LoadTextureSet(const std::string& color, const std::string& normal, const std::string& orm)
	{
		const std::string folder = "assets/gltf-samples/Models/";

		VizEngine::Material material;
		material.BaseColorTexture = std::make_shared<VizEngine::Texture>(folder + color);
		material.NormalTexture = std::make_shared<VizEngine::Texture>(folder + normal);
		material.MetallicRoughnessTexture = std::make_shared<VizEngine::Texture>(folder + orm);
		material.OcclusionTexture = material.MetallicRoughnessTexture;

		// The maps scale these factors, so 1 keeps the values of the maps
		material.Roughness = 1.0f;
		material.Metallic = 1.0f;
		return material;
	}

	// Copy everything a glTF material holds to an object
	static void ApplyMaterial(VizEngine::SceneObject& obj, const VizEngine::Material& material)
	{
		obj.Color = material.BaseColor;
		obj.Roughness = material.Roughness;
		obj.Metallic = material.Metallic;
		obj.TexturePtr = material.BaseColorTexture;
		obj.NormalTexturePtr = material.NormalTexture;
		obj.MetallicRoughnessTexturePtr = material.MetallicRoughnessTexture;
		obj.OcclusionTexturePtr = material.OcclusionTexture;
		obj.EmissiveTexturePtr = material.EmissiveTexture;
		obj.EmissiveFactor = material.EmissiveFactor;
	}

	// A small color grading LUT: dark colors turn toward teal, bright colors toward orange
	static std::unique_ptr<VizEngine::Texture3D> CreateTealOrangeLUT()
	{
		const int size = 16;
		const glm::vec3 shadowTint(0.50f, 1.05f, 1.25f);
		const glm::vec3 lightTint(1.20f, 1.00f, 0.75f);

		std::vector<float> data;
		data.reserve(size * size * size * 3);

		// Same order as CreateNeutralLUT(): red changes fastest, then green, then blue
		for (int b = 0; b < size; ++b)
		{
			for (int g = 0; g < size; ++g)
			{
				for (int r = 0; r < size; ++r)
				{
					glm::vec3 color = glm::vec3(r, g, b) / static_cast<float>(size - 1);
					float luminance = glm::dot(color, glm::vec3(0.2126f, 0.7152f, 0.0722f));

					// sqrt: the LUT works on linear colors, where most of the picture is below 0.3
					color *= glm::mix(shadowTint, lightTint, std::sqrt(luminance));
					color = glm::clamp(color, 0.0f, 1.0f);

					data.push_back(color.r);
					data.push_back(color.g);
					data.push_back(color.b);
				}
			}
		}

		return std::make_unique<VizEngine::Texture3D>(size, size, size, data.data());
	}

	// Create a grid of instanced cubes
	void SetupInstancingDemo()
	{
		// Create a dedicated cube mesh for instancing (separate VAO from scene cubes)
		m_InstancedCubeMesh = std::shared_ptr<VizEngine::Mesh>(VizEngine::Mesh::CreateCube().release());

		// Generate a grid of instance transforms
		const int gridSize = 10;
		m_InstanceCount = gridSize * gridSize;
		std::vector<glm::mat4> instanceMatrices(m_InstanceCount);

		float spacing = 3.0f;
		float offset = (gridSize - 1) * spacing * 0.5f;

		int index = 0;
		for (int z = 0; z < gridSize; z++)
		{
			for (int x = 0; x < gridSize; x++)
			{
				glm::mat4 model = glm::mat4(1.0f);
				model = glm::translate(model, glm::vec3(
					x * spacing - offset,
					5.0f,   // Elevated above scene
					z * spacing - offset
				));
				instanceMatrices[index++] = model;
			}
		}

		// Create instance VBO with transform data
		m_InstanceVBO = std::make_unique<VizEngine::VertexBuffer>(
			instanceMatrices.data(),
			static_cast<unsigned int>(m_InstanceCount * sizeof(glm::mat4))
		);

		// Setup instance attributes on the dedicated cube mesh's VAO
		// mat4 = 4 x vec4 (locations 6, 7, 8, 9)
		VizEngine::VertexBufferLayout instanceLayout;
		instanceLayout.Push<float>(4);  // Column 0 (location 6)
		instanceLayout.Push<float>(4);  // Column 1 (location 7)
		instanceLayout.Push<float>(4);  // Column 2 (location 8)
		instanceLayout.Push<float>(4);  // Column 3 (location 9)

		m_InstancedCubeMesh->GetVertexArray().LinkInstanceBuffer(*m_InstanceVBO, instanceLayout, 6);

		// Add instanced mesh to the scene so it renders through the main pipeline
		auto& instancedObj = m_Scene.Add(m_InstancedCubeMesh, "Instanced Cubes");
		instancedObj.InstanceCount = m_InstanceCount;
		instancedObj.Color = glm::vec4(m_InstanceColor, 1.0f);
		instancedObj.Active = m_ShowInstancingDemo;
		m_InstancedSceneIndex = static_cast<int>(m_Scene.Size()) - 1;

		VP_INFO("Instancing demo ready: {} instances ({}x{} grid)", m_InstanceCount, gridSize, gridSize);
	}

	// Scene Renderer (Chapter 43)
	std::unique_ptr<VizEngine::SceneRenderer> m_SceneRenderer;

	// Scene
	VizEngine::Scene m_Scene;
	VizEngine::Camera m_Camera;
	VizEngine::DirectionalLight m_Light;

	// Point lights (Chapter 37)
	glm::vec3 m_PBRLightPositions[4] = {
		glm::vec3(-10.0f,  10.0f, 10.0f),
		glm::vec3( 10.0f,  10.0f, 10.0f),
		glm::vec3(-10.0f, -10.0f, 10.0f),
		glm::vec3( 10.0f, -10.0f, 10.0f)
	};
	glm::vec3 m_PBRLightColors[4] = {  // = color * intensity
		glm::vec3(3.0f), glm::vec3(3.0f), glm::vec3(3.0f), glm::vec3(3.0f)
	};
	float m_PBRLightIntensity = 3.0f;
	int m_SmallLightCount = 0;         // Chapter 46: stress test for Forward+
	float m_SmallLightRange = 2.5f;
	glm::vec3 m_PBRLightColor = glm::vec3(1.0f);

	// Directional light: m_Light.Diffuse = color * intensity
	glm::vec3 m_SunColor = glm::vec3(1.0f, 1.0f, 0.94f);
	float m_SunIntensity = 4.0f;

	// Assets
	std::shared_ptr<VizEngine::Shader> m_DefaultLitShader;
	std::shared_ptr<VizEngine::Texture> m_DefaultTexture;
	VizEngine::Material m_Marble;
	VizEngine::Material m_Damask;
	VizEngine::Material m_Wicker;
	VizEngine::Material m_Gold;
	std::shared_ptr<VizEngine::Mesh> m_PyramidMesh;
	std::shared_ptr<VizEngine::Mesh> m_CubeMesh;
	std::shared_ptr<VizEngine::Mesh> m_PlaneMesh;

	// Framebuffer for offscreen rendering
	std::shared_ptr<VizEngine::Framebuffer> m_Framebuffer;
	std::shared_ptr<VizEngine::Texture> m_FramebufferColor;
	std::shared_ptr<VizEngine::Texture> m_FramebufferDepth;
	bool m_ShowFramebufferTexture = true;

	// Shadow map preview
	bool m_ShowShadowMap = false;

	// Skybox
	std::shared_ptr<VizEngine::Texture> m_SkyboxCubemap;
	std::unique_ptr<VizEngine::Skybox> m_Skybox;
	bool m_ShowSkybox = true;

	// IBL maps (Chapter 38)
	std::shared_ptr<VizEngine::Texture> m_IrradianceMap;
	std::shared_ptr<VizEngine::Texture> m_PrefilteredMap;
	std::shared_ptr<VizEngine::Texture> m_BRDFLut;
	bool m_UseIBL = true;
	float m_IBLIntensity = 0.3f;  // Balance between direct and ambient lighting

	// Lower hemisphere fallback
	glm::vec3 m_LowerHemisphereColor = glm::vec3(0.15f, 0.15f, 0.2f);  // Slightly blue-ish ground
	float m_LowerHemisphereIntensity = 0.5f;

	// Material System (Chapter 42)
	std::shared_ptr<VizEngine::PBRMaterial> m_PBRMaterial;

	// Stencil outlines
	bool m_EnableOutlines = true;
	glm::vec4 m_OutlineColor = glm::vec4(1.0f, 0.6f, 0.0f, 1.0f);  // Orange
	float m_OutlineScale = 1.05f;

	// Normal mapping
	bool m_EnableNormalMaps = true;
	std::shared_ptr<VizEngine::Mesh> m_SphereMesh;

	// Chapter 35: Instancing
	std::shared_ptr<VizEngine::Shader> m_InstancedShader;
	std::shared_ptr<VizEngine::Mesh> m_InstancedCubeMesh;
	std::unique_ptr<VizEngine::VertexBuffer> m_InstanceVBO;
	int m_InstanceCount = 0;
	int m_InstancedSceneIndex = -1;  // Index into m_Scene for the instanced object
	bool m_ShowInstancingDemo = false;
	glm::vec3 m_InstanceColor = glm::vec3(0.4f, 0.7f, 0.9f);  // Light blue

	// Duck model assets (for spawning)
	std::shared_ptr<VizEngine::Mesh> m_DuckMesh;
	VizEngine::Material m_DuckMaterial;

	// Runtime state
	float m_ClearColor[4] = { 0.1f, 0.1f, 0.15f, 1.0f };
	float m_RotationSpeed = 0.5f;
	int m_SelectedObject = 0;
	int m_NextObjectID = 1;  // Numbers new objects, so every name in the list stays unique

	// Engine stats
	bool m_ShowEngineStats = true;
	uint64_t m_FrameCount = 0;
	float m_FpsUpdateTimer = 0.0f;
	float m_CurrentFPS = 0.0f;
	int m_WindowWidth = 800;
	int m_WindowHeight = 800;

	// Camera controller settings
	float m_MoveSpeed = 5.0f;
	float m_SprintMultiplier = 2.5f;
	float m_LookSensitivity = 0.003f;
};

std::unique_ptr<VizEngine::Application> VizEngine::CreateApplication(VizEngine::EngineConfig& config)
{
	config.Title = "Sandbox - VizPsyche";
	config.Width = 800;
	config.Height = 800;
	return std::make_unique<Sandbox>();
}
