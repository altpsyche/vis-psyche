// Editor/src/Core/Studio.h
// Chapter 72b: Previews — a small scene with light and a camera, for the picture of a single asset.
// Chapter 72c: Thumbnails — larger pictures.
// Chapter 72g: Materials — a material on other shapes.

#pragma once

#include <VizEngine/Core/Camera.h>
#include <VizEngine/Core/Scene.h>

#include <memory>
#include <string>
#include <vector>

namespace VizEngine
{
	struct ExtraScene;
	struct RenderView;
	class Sky;
	class Texture;
}

namespace Editor
{
	inline constexpr int PictureSize = 512;  // Pixels of the longer side, for all pictures of assets (Chapter 72c)

	inline constexpr const char* MaterialBall = "builtin/sphere/1/64";  // Chapter 72g

	/** Where we look from, in degrees. 0 and 0: at the front. */
	struct StudioAngle
	{
		float Yaw = 35.0f;
		float Pitch = 20.0f;

		void Turn(float yaw, float pitch);  // Chapter 72g
		bool operator==(const StudioAngle&) const = default;
	};

	/** The camera for a square picture: as close as possible, with all these points in it. */
	VizEngine::Camera FitCamera(const std::vector<glm::vec3>& points, const StudioAngle& angle);

	/**
	 * Puts a model, a prefab, a mesh or a material into an empty scene, in the middle and always in the same size.
	 * Lights and skies of a prefab do not come along.
	 * @param shape The mesh for a material (Chapter 72g)
	 * @param points Gets all points of its meshes, for FitCamera()
	 * @return Why there is nothing to see, or an empty text
	 */
	std::string FillStudio(VizEngine::Scene& scene, const std::string& id, std::vector<glm::vec3>& points, const std::string& shape = MaterialBall);

	class Studio
	{
	public:
		glm::vec3 Background{ 0.07f };  // Before the tone mapping, like the background of a scene

		/** Loads the asset if nobody has done it yet. */
		std::string Fill(const std::string& id, const std::string& shape = MaterialBall);

		/** For the next frame. False if the scene is empty. It also loses its contents when the game is loaded again. */
		bool Look(const StudioAngle& angle);

		/** Also after Look(), as long as the scene has its contents. */
		bool IsFilled() const;
		void Clear();

		/** The picture of the last Look(), or of the frame before it. Null before the first one. */
		const std::shared_ptr<VizEngine::Texture>& GetPicture() const;

	private:
		VizEngine::ExtraScene* m_Scene = nullptr;  // They belong to the engine
		VizEngine::RenderView* m_View = nullptr;
		std::shared_ptr<VizEngine::Sky> m_Sky;
		std::vector<glm::vec3> m_Points;
		entt::entity m_Sun = entt::null;
	};
}
