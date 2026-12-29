// Tests/src/VisibilityTests.cpp
// Chapter 71c: Hiding and Locking — marks of branches, showing only some of them, and the file.

#include <doctest.h>

#include "Core/Visibility.h"

#include <VizEngine/Core/Components.h>
#include <VizEngine/Core/Paths.h>

#include <filesystem>

using namespace VizEngine;
using Editor::Mark;
using Editor::MarkState;
using Editor::Visibility;

// With the drive on Windows. Without it, the path would not be a whole one
static std::string GetPath(const std::string& name)
{
	return Paths::ToUtf8(std::filesystem::temp_directory_path() / name);
}

namespace
{
	struct Street
	{
		Scene World;
		entt::entity House = World.Create("House");
		entt::entity Roof = World.Create("Roof");
		entt::entity Chimney = World.Create("Chimney");
		entt::entity Lamp = World.Create("Lamp");
		std::filesystem::path File = std::filesystem::temp_directory_path() / "VisibilityTests.json";
		Visibility Marks{ File };

		Street()
		{
			for (entt::entity entity : { House, Roof, Chimney, Lamp })
				World.GetRegistry().emplace<Transform>(entity);
			World.SetParent(Roof, House);
			World.SetParent(Chimney, Roof);
			std::filesystem::remove(File);
			Marks.Load(GetPath("street.scene"));
		}
		~Street() { std::filesystem::remove(File); }

		MarkState Get(entt::entity entity, Mark mark = Mark::Hidden)
		{
			Marks.Update(World);
			return Marks.GetState(mark, entity);
		}
		bool IsHidden(entt::entity entity)
		{
			Marks.Update(World);
			return Marks.GetEntities(Mark::Hidden).contains(entity);
		}
	};
}

TEST_CASE("Visibility: a mark counts for everything below it")
{
	Street street;
	street.Marks.Switch(Mark::Hidden, street.World, { street.Roof });
	CHECK(street.Get(street.House) == MarkState::Below);
	CHECK(street.Get(street.Roof) == MarkState::Own);
	CHECK(street.Get(street.Chimney) == MarkState::Above);
	CHECK(street.Get(street.Lamp) == MarkState::None);
	CHECK(street.Marks.GetEntities(Mark::Hidden).size() == 2);
	CHECK(street.Get(street.Roof, Mark::Locked) == MarkState::None);  // The two do not touch each other

	// A click on the dim eye of the chimney shows the roof too
	street.Marks.Switch(Mark::Hidden, street.World, { street.Chimney });
	CHECK(street.Get(street.Roof) == MarkState::None);
	CHECK_FALSE(street.Marks.HasAny(Mark::Hidden));
}

TEST_CASE("Visibility: the first of several entities decides")
{
	Street street;
	street.Marks.Switch(Mark::Locked, street.World, { street.Lamp });
	street.Marks.Switch(Mark::Locked, street.World, { street.Roof, street.Lamp });
	CHECK(street.Get(street.Roof, Mark::Locked) == MarkState::Own);
	CHECK(street.Get(street.Lamp, Mark::Locked) == MarkState::Own);
	street.Marks.Switch(Mark::Locked, street.World, { street.Lamp, street.Roof });
	CHECK_FALSE(street.Marks.HasAny(Mark::Locked));
}

TEST_CASE("Visibility: only the selection, and back")
{
	Street street;
	street.Marks.Switch(Mark::Hidden, street.World, { street.Chimney });
	street.Marks.Isolate(street.World, { street.Roof });
	CHECK(street.IsHidden(street.House));
	CHECK(street.IsHidden(street.Lamp));
	CHECK_FALSE(street.IsHidden(street.Roof));
	CHECK_FALSE(street.IsHidden(street.Chimney));  // It was hidden, but now we want to see all of the roof
	CHECK_FALSE(street.IsHidden(street.World.Create("New")));

	// What is outside can join
	CHECK(street.Get(street.Lamp) == MarkState::Outside);
	CHECK(street.Get(street.House) == MarkState::Outside);
	street.Marks.Switch(Mark::Hidden, street.World, { street.Lamp });
	CHECK_FALSE(street.IsHidden(street.Lamp));
	CHECK(street.IsHidden(street.House));

	street.Marks.Switch(Mark::Hidden, street.World, { street.Roof });  // Only until we go back
	CHECK(street.IsHidden(street.Roof));
	street.Marks.Isolate(street.World, { street.Lamp });
	street.Marks.StopIsolating();
	CHECK_FALSE(street.IsHidden(street.House));
	CHECK(street.Get(street.Roof) == MarkState::Below);
	CHECK(street.Get(street.Chimney) == MarkState::Own);

	street.Marks.Isolate(street.World, { street.Lamp });
	street.Marks.Clear(Mark::Hidden);
	CHECK_FALSE(street.Marks.IsIsolated());
	CHECK_FALSE(street.IsHidden(street.Chimney));
}

TEST_CASE("Visibility: each scene has its own marks in the file")
{
	Street street;
	street.Marks.Switch(Mark::Hidden, street.World, { street.Roof });
	street.Marks.Isolate(street.World, { street.Lamp });
	street.Marks.Switch(Mark::Locked, street.World, { street.House });  // Writes the file, but not what is only for now

	Visibility other(street.File);
	other.Load(GetPath("street.scene"));
	other.Update(street.World);
	CHECK(other.GetState(Mark::Hidden, street.Roof) == MarkState::Own);
	CHECK(other.GetState(Mark::Locked, street.House) == MarkState::Own);
	CHECK_FALSE(other.GetEntities(Mark::Hidden).contains(street.House));

	other.Load(GetPath("forest.scene"));
	CHECK_FALSE(other.HasAny(Mark::Hidden));
	other.Load("");
	other.Switch(Mark::Hidden, street.World, { street.Lamp });
	other.SetPath(GetPath("saved.scene"));  // The new scene gets a file
	other.Load(GetPath("street.scene"));
	CHECK(other.HasAny(Mark::Locked));
	other.Load(GetPath("saved.scene"));
	other.Update(street.World);
	CHECK(other.GetState(Mark::Hidden, street.Lamp) == MarkState::Own);
}
