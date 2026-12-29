#define STB_IMAGE_IMPLEMENTATION
#define STBI_WINDOWS_UTF8  // Chapter 55: file names are UTF-8, as in the rest of the engine
#include "stb_image.h"

// Chapter 72c: it comes with tinygltf, which does not need it
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBIW_WINDOWS_UTF8
#include "stb_image_write.h"
