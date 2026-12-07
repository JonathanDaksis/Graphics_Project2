#pragma once
// Shader: loads a vertex + fragment shader from files, compiles and links them,
// and sets uniforms. Based on the Lab 4 template's shader.h.

#include <glad/glad.h>
#include <glm/glm.hpp>

#include <string>
#include <fstream>
#include <sstream>
#include <iostream>

class Shader
{
public:
    unsigned int ID = 0;   // the linked program; 0 means it failed to build

    Shader(const char* vertexPath, const char* fragmentPath)
    {
        // 1. Read both files into strings.
        std::string vertexCode = readFile(vertexPath);
        std::string fragmentCode = readFile(fragmentPath);
        const char* vCode = vertexCode.c_str();
        const char* fCode = fragmentCode.c_str();

        // 2. Compile each shader on its own.
        unsigned int vertex = glCreateShader(GL_VERTEX_SHADER);
        glShaderSource(vertex, 1, &vCode, nullptr);
        glCompileShader(vertex);
        checkCompileErrors(vertex, "VERTEX", vertexPath);

        unsigned int fragment = glCreateShader(GL_FRAGMENT_SHADER);
        glShaderSource(fragment, 1, &fCode, nullptr);
        glCompileShader(fragment);
        checkCompileErrors(fragment, "FRAGMENT", fragmentPath);

        // 3. Link them into one program.
        ID = glCreateProgram();
        glAttachShader(ID, vertex);
        glAttachShader(ID, fragment);
        glLinkProgram(ID);
        checkCompileErrors(ID, "PROGRAM", vertexPath);

        // The program keeps its own copy, so the separate shaders are no longer needed.
        glDeleteShader(vertex);
        glDeleteShader(fragment);
    }

    // Draw with this program from now on.
    void use() const { glUseProgram(ID); }

    // Send values from C++ to the shader's uniforms.
    // A misspelled name gives location -1, and OpenGL silently ignores the call.
    void setBool(const std::string& name, bool value) const
    {
        glUniform1i(glGetUniformLocation(ID, name.c_str()), (int)value);
    }
    void setInt(const std::string& name, int value) const
    {
        glUniform1i(glGetUniformLocation(ID, name.c_str()), value);
    }
    void setFloat(const std::string& name, float value) const
    {
        glUniform1f(glGetUniformLocation(ID, name.c_str()), value);
    }
    void setVec3(const std::string& name, const glm::vec3& value) const
    {
        glUniform3fv(glGetUniformLocation(ID, name.c_str()), 1, &value[0]);
    }
    void setVec3(const std::string& name, float x, float y, float z) const
    {
        glUniform3f(glGetUniformLocation(ID, name.c_str()), x, y, z);
    }
    void setMat4(const std::string& name, const glm::mat4& mat) const
    {
        glUniformMatrix4fv(glGetUniformLocation(ID, name.c_str()), 1, GL_FALSE, &mat[0][0]);
    }

private:
    // Reads a whole text file. Prints the path if it can't be opened,
    // which is almost always a wrong working directory or a typo.
    static std::string readFile(const char* path)
    {
        std::ifstream file(path);
        if (!file.is_open())
        {
            std::cerr << "ERROR::SHADER::FILE_NOT_FOUND: " << path << std::endl;
            return "";
        }
        std::stringstream stream;
        stream << file.rdbuf();
        return stream.str();
    }

    // Prints the GLSL error log (it names the line that failed).
    static void checkCompileErrors(unsigned int object, const std::string& type, const char* path)
    {
        int success;
        char infoLog[1024];
        if (type != "PROGRAM")
        {
            glGetShaderiv(object, GL_COMPILE_STATUS, &success);
            if (!success)
            {
                glGetShaderInfoLog(object, 1024, nullptr, infoLog);
                std::cerr << "ERROR::SHADER_COMPILATION (" << type << ") in " << path << "\n"
                          << infoLog << std::endl;
            }
        }
        else
        {
            glGetProgramiv(object, GL_LINK_STATUS, &success);
            if (!success)
            {
                glGetProgramInfoLog(object, 1024, nullptr, infoLog);
                std::cerr << "ERROR::PROGRAM_LINKING\n" << infoLog << std::endl;
            }
        }
    }
};
