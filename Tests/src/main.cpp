// Tests/src/main.cpp
// Chapter 54: Debug and Release Builds — runs all tests. None of them needs a window.

#define DOCTEST_CONFIG_IMPLEMENT
#include <doctest.h>

#include <VizEngine/Log.h>

int main(int argc, char** argv)
{
	VizEngine::Log::Init();  // The engine logs, so it needs its loggers. No name, so no file

	doctest::Context context(argc, argv);
	return context.run();
}
