// Editor/src/Core/SceneDocument.h
// Chapter 67e: Scene Documents — what is saved of the open scene, and what is not.

#pragma once

#include <VizEngine/Core/SceneRuntime.h>

#include <string>
#include <vector>

namespace Editor
{
	/**
	 * Knows the text of the scene when it was saved for the last time. If the scene has another text now, it has changed.
	 * So nobody has to report a change, and undoing one makes the scene clean again.
	 */
	class SceneDocument
	{
	public:
		explicit SceneDocument(VizEngine::SceneRuntime& runtime) : m_Runtime(runtime) {}

		/** After loading. The file can look different, because people edit it. So this is the text of the scene, not of the file. */
		void MarkSaved();

		/** Looks at the whole scene: 0.3 ms for the street, 11 ms for 6000 entities. Not in each frame. */
		void Compare();

		// The results of the last Compare()
		bool IsChanged() const { return m_IsChanged; }
		const std::string& GetFault() const { return m_Fault; }  // Why the scene cannot be saved, or empty

		/**
		 * @param path Such as "assets/scenes/street.scene". It becomes the path of the scene
		 * @return False if nothing was written. The log says why
		 */
		bool Save(const std::string& path);

		/** Without folder and ending. */
		std::string GetName() const;

	private:
		VizEngine::SceneRuntime& m_Runtime;
		std::string m_Saved;
		std::string m_Fault;
		bool m_IsChanged = false;
	};

	/** A camera, a sun and a sky, without any file. */
	void MakeNewScene(VizEngine::Scene& scene);

	/** The scenes of the project, such as "assets/scenes/street.scene", in the order of the alphabet. */
	std::vector<std::string> ListScenes();

	/** All folders of the project where a scene can be, such as "assets/scenes". That one is always there. */
	std::vector<std::string> ListFolders();
}
