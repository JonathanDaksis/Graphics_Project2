#pragma once
// render/Shader.h - loads a vertex + fragment shader from files, compiles and links them,
// and sets uniforms. Based on the Lab 4 template's shader.h.

#include <glad/glad.h>   // OpenGL functions
#include <glm/glm.hpp>   // vec3, mat4

#include <string>
#include <fstream>       // std::ifstream (reading the shader files)
#include <sstream>       // std::stringstream
#include <iostream>      // error messages

class Shader
{
public:
    unsigned int ID = 0;   // the linked program; 0 means it failed to build

    // Build a shader program from a vertex shader file and a fragment shader file.
    Shader(const char* vertexPath, const char* fragmentPath)
    {
        // 1. Read both files into strings.
        std::string vertexCode = readFile(vertexPath);
        std::string fragmentCode = readFile(fragmentPath);
        const char* vCode = vertexCode.c_str();
        const char* fCode = fragmentCode.c_str();

        // 2. Compile each shader on its own.
        unsigned int vertex = glCreateShader(GL_VERTEX_SHADER);      // vertex shader
        glShaderSource(vertex, 1, &vCode, nullptr);                  // give it its source code
        glCompileShader(vertex);                                     // compile
        checkCompileErrors(vertex, "VERTEX", vertexPath);            // print errors, if any

        unsigned int fragment = glCreateShader(GL_FRAGMENT_SHADER);  // fragment shader
        glShaderSource(fragment, 1, &fCode, nullptr);
        glCompileShader(fragment);
        checkCompileErrors(fragment, "FRAGMENT", fragmentPath);

        // 3. Link them into one program.
        ID = glCreateProgram();
        glAttachShader(ID, vertex);
        glAttachShader(ID, fragment);
        glLinkProgram(ID);
        checkCompileErrors(ID, "PROGRAM", vertexPath);               // print link errors, if any

        // The program keeps its own copy, so the separate shaders are no longer needed.
        glDeleteShader(vertex);
        glDeleteShader(fragment);
    }

    // Draw with this program from now on.
    void use() const { glUseProgram(ID); }

    // Send values from C++ to the shader's uniforms.
    // A misspelled name gives location -1, and OpenGL silently ignores the call.
    void setBool(const std::string& name, bool value) const            // a bool (sent as an int)
    {
        glUniform1i(glGetUniformLocation(ID, name.c_str()), (int)value);
    }
    void setInt(const std::string& name, int value) const              // an int (also texture units)
    {
        glUniform1i(glGetUniformLocation(ID, name.c_str()), value);
    }
    void setFloat(const std::string& name, float value) const          // a float
    {
        glUniform1f(glGetUniformLocation(ID, name.c_str()), value);
    }
    void setVec3(const std::string& name, const glm::vec3& value) const   // a vec3 (colour, position, direction)
    {
        glUniform3fv(glGetUniformLocation(ID, name.c_str()), 1, &value[0]);
    }
    void setVec3(const std::string& name, float x, float y, float z) const   // a vec3 from 3 numbers
    {
        glUniform3f(glGetUniformLocation(ID, name.c_str()), x, y, z);
    }
    void setMat4(const std::string& name, const glm::mat4& mat) const  // a 4x4 matrix (model, view, projection)
    {
        glUniformMatrix4fv(glGetUniformLocation(ID, name.c_str()), 1, GL_FALSE, &mat[0][0]);
    }

private:
    // Reads a whole text file. Prints the path if it can't be opened,
    // which is almost always a wrong working directory or a typo.
    static std::string readFile(const char* path)
    {
        std::ifstream file(path);
        if (!file.is_open())                                           // file missing
        {
            std::cerr << "ERROR::SHADER::FILE_NOT_FOUND: " << path << std::endl;
            return "";
        }
        std::stringstream stream;
        stream << file.rdbuf();                                        // read it all
        return stream.str();
    }

    // Prints the GLSL error log (it names the line that failed).
    static void checkCompileErrors(unsigned int object, const std::string& type, const char* path)
    {
        int success;             // 1 = OK, 0 = failed
        char infoLog[1024];      // the error message
        if (type != "PROGRAM")   // a single shader: check compiling
        {
            glGetShaderiv(object, GL_COMPILE_STATUS, &success);
            if (!success)
            {
                glGetShaderInfoLog(object, 1024, nullptr, infoLog);
                std::cerr << "ERROR::SHADER_COMPILATION (" << type << ") in " << path << "\n"
                          << infoLog << std::endl;
            }
        }
        else                     // the program: check linking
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
