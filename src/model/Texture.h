#pragma once
// model/Texture.h - texture loading for the whole game (Member C). Code: Texture.cpp.
// Every image is loaded once and cached by its path, so models and scenes can ask for
// the same file many times for free.

#include <string>
#include <glm/glm.hpp>   // vec3 (solid colours)

// Loads an image file (png, jpg, tga, bmp...) into an OpenGL texture and returns its id.
// repeat = true uses GL_REPEAT (floors, walls, most models); false uses GL_CLAMP_TO_EDGE.
// Returns 0 if the file can't be read (and prints the path it tried).
unsigned int loadTexture(const std::string& path, bool repeat = true);

// Same, but from bytes already in memory (textures embedded inside .fbx / .glb files).
// cacheKey must be unique per image, e.g. "<model path>*0".
unsigned int loadTextureFromMemory(const unsigned char* data, int size, const std::string& cacheKey);

// Same, but from raw RGBA pixels (the rare uncompressed embedded texture).
unsigned int loadTextureFromPixels(const unsigned char* rgba, int width, int height, const std::string& cacheKey);

// A 1x1 texture of one colour. Used for mesh parts that only have a material colour,
// so they draw in that colour instead of showing whatever texture was bound last.
unsigned int solidColorTexture(const glm::vec3& color);

// A grey checker texture for placeholder cubes while a model is missing.
unsigned int placeholderTexture();
