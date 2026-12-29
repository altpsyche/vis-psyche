// VizEngine/src/VizEngine/Core/Assets.h
// Chapter 56: Asset Manager — loads every file once and gives the same object to everybody.
// Chapter 56b: Shared Materials — materials, and textures as color or data.
// Chapter 57: Hot Reload — ReloadChanged and GetBrokenFiles.
// Chapter 58b: Environment — skies.
// Chapter 59: Scene Files — a missing mesh is a pink cube.
// Chapter 60: Prefabs — GetPrefab and LoadPrefab.
// Chapter 60b: Editing Prefabs — a change reaches the prefabs that contain the changed one.
// Chapter 70c: Values of Materials — which files have materials with other values, saving and reverting them.
// Chapter 70d: Lists and Prefab References — FindID for prefabs.
// Chapter 70e: Undo System — GetMaterialTexts.
// Chapter 72d: Changing Files — Rename.

#pragma once

#include "VizEngine/Core.h"
#include "VizEngine/Core/Material.h"
#include "VizEngine/Core/Mesh.h"
#include "VizEngine/Core/Model.h"
#include "VizEngine/OpenGL/Texture.h"
#include "VizEngine/Renderer/Sky.h"
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace VizEngine
{
	struct Prefab;

	/**
	 * Owns the models, meshes, materials, textures and skies of the program. The ID of an asset is a text:
	 *   assets/Duck.glb             a file, see Paths (Chapter 55)
	 *   assets/Duck.glb#mesh/0      a part of a glTF file, with its number in the file
	 *   assets/Duck.glb#texture/0
	 *   assets/Duck.glb#material/0
	 *   assets/gold.material        a material file (Chapter 56b)
	 *   assets/evening.hdr          a sky (Chapter 58b)
	 *   assets/lamp.prefab          a prefab (Chapter 60)
	 *   builtin/cube                a shape of the engine: cube, pyramid,
	 *   builtin/plane/20/5          plane with its size and the repeats of the texture,
	 *   builtin/sphere/1/32         sphere with its radius and segments
	 * Everything here runs on the main thread, because it calls OpenGL.
	 */
	class VizEngine_API Assets
	{
	public:
		/**
		 * nullptr if the file is missing or broken. The log says so once.
		 */
		static std::shared_ptr<Model> GetModel(const std::string& path);

		/**
		 * Never nullptr: a pink cube shows where a mesh is missing (Chapter 59). See Mesh::IsMissing().
		 */
		static std::shared_ptr<Mesh> GetMesh(const std::string& id);

		/**
		 * Never nullptr: a pink material shows where a file is missing (Chapter 56b).
		 */
		static std::shared_ptr<Material> GetMaterial(const std::string& id);

		/**
		 * Write a material to a file. The path becomes its ID (Chapter 56b).
		 */
		static bool SaveMaterial(const std::shared_ptr<Material>& material, const std::string& path);

		// ----- Changed materials (Chapter 70c). A file is a material file, or a prefab with materials inside -----

		/** Files whose materials have other values in memory. Compares all of them, so not for each frame. RemoveUnused() forgets those that nobody uses. */
		static std::vector<std::string> GetChangedMaterials();

		/** Write the changed values into this file. In a prefab, everything else stays as it is. */
		static bool SaveMaterials(const std::string& path);

		/** The materials get the values of the file again. */
		static void RevertMaterials(const std::string& path);

		/** All changed materials as one text, for a second copy of what is not saved. Empty if there are none. */
		static std::string WriteChangedMaterials();
		static void ReadChangedMaterials(const std::string& text);

		/** The values of all files with materials, changed or not, by path (Chapter 70e). ReadChangedMaterials() can read each text. */
		static std::map<std::string, std::string> GetMaterialTexts();

		/**
		 * Never nullptr: a pink texture shows where a file is missing.
		 * @param use If two materials use one image in different ways, it is loaded twice (Chapter 56b)
		 */
		static std::shared_ptr<Texture> GetTexture(const std::string& id, TextureUse use);

		/**
		 * A sky from an HDR photo of all directions (Chapter 58b).
		 * nullptr for an empty text, which means no sky. A pink sky shows where a file is missing.
		 */
		static std::shared_ptr<Sky> GetSky(const std::string& id);

		/**
		 * The contents of a prefab file (Chapter 60). Never nullptr, but it can be marked as missing.
		 * After a change of the file, or of a prefab inside (Chapter 60b), this returns a new object.
		 * A copy keeps the one it was made from until UpdatePrefabs().
		 */
		static std::shared_ptr<const Prefab> GetPrefab(const std::string& path);

		/**
		 * Read the file now, also if it is known already.
		 */
		static std::shared_ptr<const Prefab> LoadPrefab(const std::string& path);

		/**
		 * The other way round. Empty for an object that does not come from here.
		 */
		static std::string FindID(const std::shared_ptr<Mesh>& mesh);
		static std::string FindID(const std::shared_ptr<Material>& material);
		static std::string FindID(const std::shared_ptr<Texture>& texture);
		static std::string FindID(const std::shared_ptr<Sky>& sky);
		static std::string FindID(const std::shared_ptr<const Prefab>& prefab);  // Its path, also of an older version (Chapter 70d)

		struct Entry
		{
			std::string ID;
			long Users;  // Pointers outside of Assets. For a model, those to its parts count too
		};
		static std::vector<Entry> GetList();

		/**
		 * Load every texture, material and prefab again whose file was written. The objects stay the same and
		 * get new contents, except for prefabs (Chapter 60). A material with unsaved values keeps them (Chapter 70c). If the new file has an error, the old contents stay (Chapter 57).
		 * Models and skies are not reloaded.
		 */
		static void ReloadChanged();

		/**
		 * Files of textures, materials, prefabs and skies that are missing or have an error (Chapter 57),
		 * and the IDs of missing meshes that somebody uses (Chapter 59).
		 */
		static std::set<std::string> GetBrokenFiles();

		/**
		 * After files got other names (Chapter 72d). Models, textures and skies stay loaded under their new IDs.
		 * Materials, prefabs and everything that was missing are forgotten. Load the scene again after this.
		 * @param getNewID Gets the old ID. An empty text means that the file has other contents now, or is gone
		 */
		static void Rename(const std::function<std::string(const std::string& id)>& getNewID);

		/**
		 * Free what nobody uses. Until then an asset stays loaded, also without users.
		 */
		static void RemoveUnused();

		/**
		 * Free everything. The engine calls it while the OpenGL context still exists.
		 */
		static void Clear();

		/**
		 * One spelling for each asset, so that "assets/./Duck.glb" is not loaded a second time.
		 * Empty if the text cannot be an ID. Does not look if the asset exists.
		 */
		static std::string CleanID(const std::string& id);
	};
}
