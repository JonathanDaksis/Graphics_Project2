// model/Texture.cpp - texture loading for the whole game (Member C). Declared in Texture.h.
#include "model/Texture.h"

#include <glad/glad.h>   // OpenGL functions

// stb_image's implementation is compiled here and ONLY here. Anyone else who needs
// stb_image includes <stb_image.h> without this define, or the linker reports
// "multiple definition" errors.
#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#include <iostream>        // error messages
#include <unordered_map>   // the texture cache
#include <vector>
#include <cstdio>          // std::snprintf

// Texture cache: path (or cache key) -> texture id. Each image is loaded only once.
static std::unordered_map<std::string, unsigned int>& cache()
{
    static std::unordered_map<std::string, unsigned int> textures;
    return textures;
}

// Uploads pixels to a new texture with mipmaps. channels is 1 (grey), 2 (grey + alpha), 3 or 4.
static unsigned int upload(const unsigned char* pixels, int width, int height, int channels, bool repeat)
{
    GLenum format = GL_RGB;                                  // colour format from the channel count
    if (channels == 1)      format = GL_RED;
    else if (channels == 2) format = GL_RG;
    else if (channels == 3) format = GL_RGB;
    else if (channels == 4) format = GL_RGBA;

    unsigned int id;
    glGenTextures(1, &id);                                   // create the texture
    glBindTexture(GL_TEXTURE_2D, id);

    // Rows of odd-width RGB images are not 4-byte aligned; this stops them coming out skewed.
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, format, GL_UNSIGNED_BYTE, pixels);   // pixels to the GPU
    glGenerateMipmap(GL_TEXTURE_2D);                                                               // smaller copies for far away

    // Grey images: copy red into green and blue so they aren't drawn red (and, for
    // grey + alpha, read alpha from the second channel).
    if (channels == 1)
    {
        GLint swizzle[] = { GL_RED, GL_RED, GL_RED, GL_ONE };
        glTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_RGBA, swizzle);
    }
    else if (channels == 2)
    {
        GLint swizzle[] = { GL_RED, GL_RED, GL_RED, GL_GREEN };
        glTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_RGBA, swizzle);
    }

    GLint wrap = repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE;      // texture wrap: repeat, or stretch the edge
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);   // smooth when far
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);                 // smooth when close

    glBindTexture(GL_TEXTURE_2D, 0);
    return id;
}

// Load an image file into a texture (or return the cached one).
unsigned int loadTexture(const std::string& path, bool repeat)
{
    auto it = cache().find(path);                            // loaded before?
    if (it != cache().end())
        return it->second;                                   // yes: reuse it

    // No stbi_set_flip_vertically_on_load here: the model loader already flips the
    // texture coordinates (aiProcess_FlipUVs). Flipping both would undo it.
    int width, height, channels;                             // image size and colour channels
    unsigned char* data = stbi_load(path.c_str(), &width, &height, &channels, 0);   // read the image file
    if (!data)                                               // missing or unreadable
    {
        std::cerr << "Texture failed to load at path: " << path << std::endl;
        return 0;
    }

    unsigned int id = upload(data, width, height, channels, repeat);   // to the GPU
    stbi_image_free(data);                                   // the CPU copy is no longer needed
    cache()[path] = id;                                      // remember it
    return id;
}

// Load an image stored inside a model file (bytes in memory).
unsigned int loadTextureFromMemory(const unsigned char* bytes, int size, const std::string& cacheKey)
{
    auto it = cache().find(cacheKey);
    if (it != cache().end())
        return it->second;

    int width, height, channels;
    unsigned char* data = stbi_load_from_memory(bytes, size, &width, &height, &channels, 0);   // decode the png / jpg bytes
    if (!data)
    {
        std::cerr << "Embedded texture failed to decode: " << cacheKey << std::endl;
        return 0;
    }

    unsigned int id = upload(data, width, height, channels, true);
    stbi_image_free(data);
    cache()[cacheKey] = id;
    return id;
}

// Make a texture from raw RGBA pixels.
unsigned int loadTextureFromPixels(const unsigned char* rgba, int width, int height, const std::string& cacheKey)
{
    auto it = cache().find(cacheKey);
    if (it != cache().end())
        return it->second;

    unsigned int id = upload(rgba, width, height, 4, true);
    cache()[cacheKey] = id;
    return id;
}

// A 1x1 texture of one colour (for parts with no texture).
unsigned int solidColorTexture(const glm::vec3& color)
{
    unsigned char rgb[3] = {                                 // the colour as 0..255 bytes
        (unsigned char)(glm::clamp(color.r, 0.0f, 1.0f) * 255.0f),
        (unsigned char)(glm::clamp(color.g, 0.0f, 1.0f) * 255.0f),
        (unsigned char)(glm::clamp(color.b, 0.0f, 1.0f) * 255.0f)
    };
    char key[32];                                            // cache key, e.g. "#solidff0000"
    std::snprintf(key, sizeof(key), "#solid%02x%02x%02x", rgb[0], rgb[1], rgb[2]);

    auto it = cache().find(key);
    if (it != cache().end())
        return it->second;

    unsigned int id = upload(rgb, 1, 1, 3, true);
    cache()[key] = id;
    return id;
}

// A grey checker texture for a missing model's placeholder cube.
unsigned int placeholderTexture()
{
    const std::string key = "#placeholder";
    auto it = cache().find(key);
    if (it != cache().end())
        return it->second;

    // 64x64 checker of two greys, 8 squares across.
    const int size = 64;
    std::vector<unsigned char> pixels(size * size * 3);
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++)
        {
            bool dark = ((x / 8) + (y / 8)) % 2 == 0;        // which checker square
            unsigned char c = dark ? 90 : 160;               // dark or light grey
            unsigned char* p = &pixels[(y * size + x) * 3];
            p[0] = p[1] = p[2] = c;
        }

    unsigned int id = upload(pixels.data(), size, size, 3, true);
    cache()[key] = id;
    return id;
}
