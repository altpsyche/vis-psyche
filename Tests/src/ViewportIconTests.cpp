// Tests/src/ViewportIconTests.cpp
// Chapter 71b: Viewport Helpers — icons, their image, and components that draw themselves.

#include <doctest.h>

#include "Core/HierarchyLines.h"
#include "Core/IconImage.h"
#include "Core/ViewportIcons.h"
#include "Icons.h"

#include <VizEngine/Core/ComponentRegistry.h>
#include <VizEngine/Core/Light.h>
#include <VizEngine/Renderer/EntityShapes.h>
#include <VizEngine/Renderer/RenderView.h>

#include <algorithm>
#include <string>

using namespace VizEngine;

namespace
{
	struct Fence
	{
		float Length = 2.0f;
		void DrawShape(const ShapeInput& input) const
		{
			const glm::vec3 start(input.Matrix[3]);
			input.Lines.Line(start, start + glm::vec3(Length, 0.0f, 0.0f), glm::vec4(1.0f));
		}
	};

	struct Gate { float Width = 1.0f; };
	void DrawGate(const Gate& gate, const ShapeInput& input)
	{
		input.Lines.Sphere(glm::vec3(input.Matrix[3]), gate.Width, glm::vec4(1.0f));
	}

	const char* const Road = "\xEF\x80\x98";

	void RegisterOnce()
	{
		static const bool isDone = []
		{
			ComponentRegistry::Register<Fence>("Test Fence").Field("Length", &Fence::Length).Shape<&Fence::DrawShape>().Icon(Road);
			ComponentRegistry::Register<Gate>("Test Gate").Shape<&DrawGate>();
			return true;
		}();
		(void)isDone;
	}
}

TEST_CASE("Icons: which entity has which one")
{
	RegisterOnce();
	Scene scene;
	auto& registry = scene.GetRegistry();
	const auto add = [&](const char* name) { const entt::entity entity = scene.Create(name); registry.emplace<Transform>(entity); return entity; };

	const entt::entity lamp = add("Lamp");
	registry.get<Transform>(lamp).Position = glm::vec3(1.0f, 2.0f, 3.0f);
	registry.emplace<PointLight>(lamp).Diffuse = glm::vec3(40.0f, 20.0f, 0.0f);
	const entt::entity camera = add("Camera");
	registry.emplace<CameraLens>(camera);
	registry.emplace<PointLight>(camera);  // Only one icon
	const entt::entity fence = add("Fence");
	registry.emplace<Fence>(fence);
	registry.emplace<PointLight>(fence);   // The game knows better what it is
	add("Empty");
	registry.emplace<DirectionalLight>(scene.Create("Sun without a place"));

	const glm::vec3 white(1.0f);
	Editor::IconOptions options;
	entt::sparse_set hidden;  // Chapter 71c
	const auto list = [&]
	{
		scene.UpdateWorldTransforms();
		return Editor::ListIcons(scene, options, white, hidden);
	};
	const auto find = [&](entt::entity entity) -> std::string
	{
		const auto icons = list();
		const auto found = std::find_if(icons.begin(), icons.end(), [&](const auto& icon) { return icon.Entity == entity; });
		return found != icons.end() ? found->Letter : "";
	};

	CHECK(list().size() == 3);
	CHECK(find(lamp) == Editor::Icons::Bulb);
	CHECK(find(camera) == Editor::Icons::Camera);
	CHECK(find(fence) == Road);

	const auto icons = list();
	const auto bulb = std::find_if(icons.begin(), icons.end(), [&](const auto& icon) { return icon.Entity == lamp; });
	CHECK(bulb->Position == glm::vec3(1.0f, 2.0f, 3.0f));
	CHECK(bulb->Color == glm::vec3(1.0f, 0.5f, 0.0f));  // Without its brightness

	options.Game = false;
	CHECK(find(fence) == Editor::Icons::Bulb);
	options.Lights = false;
	CHECK(list().size() == 1);
	options = {};
	scene.SetEnabled(lamp, false);
	CHECK(find(lamp).empty());
	options.Show = true;
	hidden.push(fence);
	CHECK(find(fence).empty());
	CHECK(list().size() == 1);
	hidden.clear();
	options.Show = false;
	CHECK(list().empty());

	// The tree shows it too
	CHECK(std::string(Editor::FindGameIcon(scene, fence)) == Road);
	const entt::entity gate = add("Gate");
	registry.emplace<Gate>(gate);
	CHECK(Editor::FindGameIcon(scene, gate) == nullptr);
	CHECK(Editor::ListIconLetters().count(Road) == 1);
}

TEST_CASE("Icons: the image contains distances")
{
	const std::filesystem::path font = std::filesystem::path(TEST_EDITOR_RESOURCES) / "fonts" / "FontAwesome6-Solid.ttf";
	const std::string unknown = "\xEE\x80\x80";
	const Editor::IconImage image = Editor::MakeIconImage(font, { Editor::Icons::Circle, Editor::Icons::Camera, unknown, "x" });

	REQUIRE(image.Areas.size() == 2);
	CHECK(image.Areas.count(unknown) == 0);
	CHECK(image.Pixels.size() == static_cast<size_t>(image.Width) * image.Height);

	for (const auto& [letter, area] : image.Areas)
	{
		// The border of each square is outside of the letter, and its middle row is not
		const int left = static_cast<int>(area.x * image.Width + 0.5f), right = static_cast<int>(area.z * image.Width + 0.5f);
		CHECK(right - left == image.Height);
		unsigned char largest = 0;
		for (int y = 0; y < image.Height; y++)
		{
			CHECK(image.Pixels[y * image.Width + left] < 32);
			CHECK(image.Pixels[y * image.Width + right - 1] < 32);
			for (int x = left; x < right; x++)
				largest = std::max(largest, image.Pixels[y * image.Width + x]);
		}
		CHECK(largest > 160);
	}

	CHECK(Editor::MakeIconImage("no such file.ttf", { Editor::Icons::Camera }).Areas.empty());
}

TEST_CASE("Shapes: a component of the game draws itself")
{
	RegisterOnce();
	Scene scene;
	auto& registry = scene.GetRegistry();
	const entt::entity fence = scene.Create("Fence");
	registry.emplace<Transform>(fence).Position = glm::vec3(0.0f, 0.0f, 5.0f);
	registry.emplace<Fence>(fence).Length = 3.0f;
	const entt::entity gate = scene.Create("Gate");
	registry.emplace<Transform>(gate);
	registry.emplace<Gate>(gate);
	scene.UpdateWorldTransforms();

	RenderView view("Test", 1, 1, false);
	const LineList& lines = view.Lines;
	DrawEntityShapes(view, scene, { fence }, false, 1.0f, nullptr);
	REQUIRE(lines.GetLines().size() == 1 + 3);  // And its axes, because there is no mesh
	CHECK(lines.GetLines()[0].To == glm::vec4(3.0f, 0.0f, 5.0f, 1.0f));

	view.Lines.Clear();
	DrawEntityShapes(view, scene, {}, true, 1.0f, nullptr);
	CHECK(lines.GetLines().size() == 1 + 96);
}
