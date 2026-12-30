/* ProjectM-PC26: damaged files can claim any size. Nothing larger can be used as a texture. */
#define STBI_MAX_DIMENSIONS 16384
/* All pixels of a DDS image together. */
#define SOIL_MAX_IMAGE_PIXELS (8192 * 8192)
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#include "stbi_DDS.h"
#include "stbi_DDS_c.h"
