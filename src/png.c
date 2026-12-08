/* PNG files, written by stb_image_write (third_party/stb) through SDL's file
 * functions, which take UTF-8 paths everywhere. */
#include "sdl2-re/png.h"

#include <SDL.h>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_WRITE_STATIC
#define STBI_WRITE_NO_STDIO
#include "../third_party/stb/stb_image_write.h"

typedef struct PngFile {
    SDL_RWops *file;
    int failed;
} PngFile;

static void WritePngData(void *context, void *data, int size)
{
    PngFile *png;

    png = (PngFile *)context;
    if (SDL_RWwrite(png->file, data, 1, (size_t)size) != (size_t)size)
        png->failed = 1;
}

int SdlWritePng(const char *path, const unsigned char *pixels, int width,
                int height, int channels, ptrdiff_t stride)
{
    PngFile png;
    int written;

    if (path == NULL || pixels == NULL || width <= 0 || height <= 0 || channels < 1 || channels > 4)
        return 0;
    png.file = SDL_RWFromFile(path, "wb");
    if (png.file == 0)
        return 0;
    png.failed = 0;
    written = stbi_write_png_to_func(WritePngData, &png, width, height, channels, pixels, stride);
    if (SDL_RWclose(png.file) != 0)
        png.failed = 1;
    return written && !png.failed;
}
