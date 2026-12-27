// VizEngine/src/VizEngine/Core/TinyGLTF.cpp
// Silence MSVC warnings in vendor code

#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable: 4018 4267 4244 4706)
#endif

#define TINYGLTF_IMPLEMENTATION
#define TINYGLTF_NO_INCLUDE_STB_IMAGE
#define TINYGLTF_NO_STB_IMAGE_WRITE
#define TINYGLTF_NO_INCLUDE_STB_IMAGE_WRITE

#include "stb_image.h"  // We already have this
#include "tiny_gltf.h"

#ifdef _MSC_VER
#pragma warning(pop)
#endif
