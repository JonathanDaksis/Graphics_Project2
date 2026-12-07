#include "model/Texture.h"

#include <glad/glad.h>

// stb_image's implementation is compiled here and ONLY here. Anyone else who needs
// stb_image includes <stb_image.h> without this define, or the linker reports
// "multiple definition" errors.
#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#include <iostream>
#include <unordered_map>
#include <vector>
#include <cstdio>

// path (or cache key) -> texture id
static std::unordered_map<std::string, unsigned int>& cache()
{
    static std::unordered_map<std::string, unsigned int> textures;
    return textures;
}

// Uploads pixels to a new texture with mipmaps. channels is 1 (grey), 2 (grey + alpha), 3 or 4.
static unsigned int upload(const unsigned char* pixels, int width, int height, int channels, bool repeat)
{
    GLenum format = GL_RGB;
    if (channels == 1)      format = GL_RED;
    else if (channels == 2) format = GL_RG;
    else if (channels == 3) format = GL_RGB;
    else if (channels == 4) format = GL_RGBA;

    unsigned int id;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);

    // Rows of odd-width RGB images are not 4-byte aligned; this stops them coming out skewed.
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, format, GL_UNSIGNED_BYTE, pixels);
    glGenerateMipmap(GL_TEXTURE_2D);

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

    GLint wrap = repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    glBindTexture(GL_TEXTURE_2D, 0);
    return id;
}

unsigned int loadTexture(const std::string& path, bool repeat)
{
    auto it = cache().find(path);
    if (it != cache().end())
        return it->second;

    // No stbi_set_flip_vertically_on_load here: the model loader already flips the
    // texture coordinates (aiProcess_FlipUVs). Flipping both would undo it.
    int width, height, channels;
    unsigned char* data = stbi_load(path.c_str(), &width, &height, &channels, 0);
    if (!data)
    {
        std::cerr << "Texture failed to load at path: " << path << std::endl;
        return 0;
    }

    unsigned int id = upload(data, width, height, channels, repeat);
    stbi_image_free(data);
    cache()[path] = id;
    return id;
}

unsigned int loadTextureFromMemory(const unsigned char* bytes, int size, const std::string& cacheKey)
{
    auto it = cache().find(cacheKey);
    if (it != cache().end())
        return it->second;

    int width, height, channels;
    unsigned char* data = stbi_load_from_memory(bytes, size, &width, &height, &channels, 0);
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

unsigned int loadTextureFromPixels(const unsigned char* rgba, int width, int height, const std::string& cacheKey)
{
    auto it = cache().find(cacheKey);
    if (it != cache().end())
        return it->second;

    unsigned int id = upload(rgba, width, height, 4, true);
    cache()[cacheKey] = id;
    return id;
}

unsigned int solidColorTexture(const glm::vec3& color)
{
    unsigned char rgb[3] = {
        (unsigned char)(glm::clamp(color.r, 0.0f, 1.0f) * 255.0f),
        (unsigned char)(glm::clamp(color.g, 0.0f, 1.0f) * 255.0f),
        (unsigned char)(glm::clamp(color.b, 0.0f, 1.0f) * 255.0f)
    };
    char key[32];
    std::snprintf(key, sizeof(key), "#solid%02x%02x%02x", rgb[0], rgb[1], rgb[2]);

    auto it = cache().find(key);
    if (it != cache().end())
        return it->second;

    unsigned int id = upload(rgb, 1, 1, 3, true);
    cache()[key] = id;
    return id;
}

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
            bool dark = ((x / 8) + (y / 8)) % 2 == 0;
            unsigned char c = dark ? 90 : 160;
            unsigned char* p = &pixels[(y * size + x) * 3];
            p[0] = p[1] = p[2] = c;
        }

    unsigned int id = upload(pixels.data(), size, size, 3, true);
    cache()[key] = id;
    return id;
}
