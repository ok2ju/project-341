/* The implementations of the three stb headers that PLAN 2 names. Each stb header is compiled in
   exactly one file that defines its IMPLEMENTATION macro; this is that file. */

#define STB_TRUETYPE_IMPLEMENTATION
#include <stb_truetype.h>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

/* PNG and JPEG only, from memory: `render` reads the files itself. */
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>
