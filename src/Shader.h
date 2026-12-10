// ============================================================================
// Shader.h  -  CST-310 Project 10 (Advanced Shaders 2 - final project)
//
// A small shader-program class in the same style as the course's shader class
// (NewShaderClass): it reads a vertex (.vs) and fragment (.frag) file from disk,
// compiles and links them, reports any errors, and exposes Use() plus a few
// uniform-setter helpers. Keeping shader loading in one class matches the
// pattern used throughout the CST-310 examples. This project uses five of these
// programs (skybox, environment-mapped sphere, parallax cube, bump cylinder,
// and the checkerboard ground), so the helpers below cover every uniform type
// those programs need: int (sampler units), float (scalars), vec3, mat3
// (the normal matrix) and mat4 (model / view / projection).
// ============================================================================
#ifndef SHADER_H
#define SHADER_H

#include <string>
#include <fstream>
#include <sstream>
#include <iostream>
#include <GL/glew.h>

class Shader
{
public:
    GLuint Program;   // the linked program's handle

    // Build the program from a vertex-shader path and a fragment-shader path.
    Shader(const GLchar* vertexPath, const GLchar* fragmentPath)
    {
        // 1. Read both shader files into strings.
        std::string vertexCode, fragmentCode;
        std::ifstream vShaderFile, fShaderFile;
        vShaderFile.exceptions(std::ifstream::badbit);
        fShaderFile.exceptions(std::ifstream::badbit);
        try
        {
            vShaderFile.open(vertexPath);
            fShaderFile.open(fragmentPath);
            std::stringstream vStream, fStream;
            vStream << vShaderFile.rdbuf();
            fStream << fShaderFile.rdbuf();
            vShaderFile.close();
            fShaderFile.close();
            vertexCode   = vStream.str();
            fragmentCode = fStream.str();
        }
        catch (std::ifstream::failure&)
        {
            std::cout << "ERROR::SHADER: file not read: "
                      << vertexPath << " / " << fragmentPath << std::endl;
        }
        const GLchar* vShaderCode = vertexCode.c_str();
        const GLchar* fShaderCode = fragmentCode.c_str();

        // 2. Compile the vertex and fragment shaders.
        GLuint vertex = glCreateShader(GL_VERTEX_SHADER);
        glShaderSource(vertex, 1, &vShaderCode, NULL);
        glCompileShader(vertex);
        checkCompile(vertex, "VERTEX");

        GLuint fragment = glCreateShader(GL_FRAGMENT_SHADER);
        glShaderSource(fragment, 1, &fShaderCode, NULL);
        glCompileShader(fragment);
        checkCompile(fragment, "FRAGMENT");

        // 3. Link them into the final program, then delete the parts.
        this->Program = glCreateProgram();
        glAttachShader(this->Program, vertex);
        glAttachShader(this->Program, fragment);
        glLinkProgram(this->Program);
        checkLink(this->Program);

        glDeleteShader(vertex);
        glDeleteShader(fragment);
    }

    // Activate the program for subsequent draw calls.
    void Use() const { glUseProgram(this->Program); }

    // --- Uniform helpers ----------------------------------------------------
    void setInt(const GLchar* name, int v) const {
        glUniform1i(glGetUniformLocation(Program, name), v);
    }
    void setFloat(const GLchar* name, float v) const {
        glUniform1f(glGetUniformLocation(Program, name), v);
    }
    void setVec3(const GLchar* name, float x, float y, float z) const {
        glUniform3f(glGetUniformLocation(Program, name), x, y, z);
    }
    // Upload a column-major 3x3 matrix (the normal matrix).
    void setMat3(const GLchar* name, const float* m) const {
        glUniformMatrix3fv(glGetUniformLocation(Program, name), 1, GL_FALSE, m);
    }
    // Upload a column-major 4x4 matrix (transpose = GL_FALSE).
    void setMat4(const GLchar* name, const float* m) const {
        glUniformMatrix4fv(glGetUniformLocation(Program, name), 1, GL_FALSE, m);
    }

private:
    void checkCompile(GLuint shader, const char* type)
    {
        GLint success;
        GLchar log[1024];
        glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
        if (!success)
        {
            glGetShaderInfoLog(shader, 1024, NULL, log);
            std::cout << "ERROR::SHADER::" << type << "::COMPILE\n" << log << std::endl;
        }
    }
    void checkLink(GLuint program)
    {
        GLint success;
        GLchar log[1024];
        glGetProgramiv(program, GL_LINK_STATUS, &success);
        if (!success)
        {
            glGetProgramInfoLog(program, 1024, NULL, log);
            std::cout << "ERROR::SHADER::PROGRAM::LINK\n" << log << std::endl;
        }
    }
};

#endif
