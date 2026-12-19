/**************************************************************************
 *   Copyright (C) 2017 by David S. Register                               *
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 *   This program is distributed in the hope that it will be useful,       *
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of        *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         *
 *   GNU General Public License for more details.                          *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program; if not, see <https://www.gnu.org/licenses/>. *
 **************************************************************************/

/**
 * \file
 *
 * OpenGL shader interface
 */

#ifndef SHADERS_H_
#define SHADERS_H_

#include "gl_headers.h"

#include <cstring>
#include <memory>
#include <string>
#include <unordered_map>

#ifdef __ANDROID__
#include <QDebug>
#include "qlogging.h"
#endif

class GLShaderProgram;  // forward

extern GLShaderProgram *pAALine_shader_program[2];
extern GLShaderProgram *pcolor_tri_shader_program[2];
extern GLShaderProgram *ptexture_2D_shader_program[2];
extern GLShaderProgram *pcircle_filled_shader_program[2];
extern GLShaderProgram *ptexture_2DA_shader_program[2];
extern GLShaderProgram *pring_shader_program[2];

extern GLint texture_2DA_shader_program;

extern const GLchar *preamble;

/**
 * Wrapper class for OpenGL shader programs. Encapsulates an OpenGL shader
 * program, providing methods for compiling shaders, linking the program, and
 * setting uniform variables.
 */
class GLShaderProgram {
public:
  GLShaderProgram() : programId_(0), linked_(false) {
    programId_ = glCreateProgram();
  }
  ~GLShaderProgram() { glDeleteProgram(programId_); }

  bool addShaderFromSource(std::string const &shaderSource, GLenum shaderType) {
    char const *shaderCStr = shaderSource.c_str();
    GLuint shaderId = glCreateShader(shaderType);

    GLchar const *files[] = {preamble, shaderCStr};
    GLint lengths[] = {(GLint)strlen(preamble), (GLint)strlen(shaderCStr)};

    glShaderSource(shaderId, 2, files, lengths);

    glCompileShader(shaderId);
    glGetShaderiv(shaderId, GL_COMPILE_STATUS, &success);
    if (!success) {
      GLint logLength = 0;
      glGetShaderiv(shaderId, GL_INFO_LOG_LENGTH, &logLength);
      if (logLength > 0) {
        auto log = std::unique_ptr<char[]>(new char[logLength]);
        glGetShaderInfoLog(shaderId, logLength, &logLength, log.get());
        printf("ERROR::SHADER::COMPILATION_FAILED\n%s\n", log.get());
#ifdef USE_ANDROID_GLES2
        qDebug() << "SHADER COMPILE ERROR  " << log.get();
        qDebug() << shaderCStr;
#endif
      }
      return false;
    }

    glAttachShader(programId_, shaderId);
    return true;
  }

  bool linkProgram() {
    glLinkProgram(programId_);
    glGetProgramiv(programId_, GL_LINK_STATUS,
                   &linkSuccess);  // requesting the status
    if (linkSuccess == GL_FALSE) {
      GLint logLength = 0;
      glGetShaderiv(programId_, GL_INFO_LOG_LENGTH, &logLength);
      if (logLength > 0) {
        auto log = std::unique_ptr<char[]>(new char[logLength]);
        glGetShaderInfoLog(programId_, logLength, &logLength, log.get());
        printf("ERROR::SHADER::LINK_FAILED\n%s\n", log.get());
      }
      return false;
    }
    linked_ = true;
    // Resolve all hot attribute/uniform locations once at link time.
    m_attr_position = glGetAttribLocation(programId_, "position");
    m_attr_aPos = glGetAttribLocation(programId_, "aPos");
    m_attr_aUV = glGetAttribLocation(programId_, "aUV");
    ResolveUniform("MVMatrix", m_u_MVMatrix);
    ResolveUniform("TransformMatrix", m_u_TransformMatrix);
    ResolveUniform("color", m_u_color);
    ResolveUniform("uTex", m_u_uTex);
    ResolveUniform("uViewPort", m_u_uViewPort);
    ResolveUniform("uLineWidth", m_u_uLineWidth);
    ResolveUniform("uBlendFactor", m_u_uBlendFactor);
    ResolveUniform("circle_radius", m_u_circle_radius);
    ResolveUniform("circle_center", m_u_circle_center);
    ResolveUniform("circle_color", m_u_circle_color);
    ResolveUniform("border_color", m_u_border_color);
    ResolveUniform("border_width", m_u_border_width);
    ResolveUniform("ring_width", m_u_ring_width);
    ResolveUniform("sector_1", m_u_sector_1);
    ResolveUniform("sector_2", m_u_sector_2);
    ResolveUniform("brightness", m_u_brightness);
    return true;
  }

  void Bind() { glUseProgram(programId_); }
  void UnBind() {
    glDisableVertexAttribArray(0);
    glUseProgram(0);
  }

  void SetUniform1f(const char *name, float value) {
    GLint loc = getUniformLocation(name);
    glUniform1f(loc, value);
  }
  void SetUniform2fv(const char *name, float *value) {
    GLint loc = getUniformLocation(name);
    glUniform2fv(loc, 1, value);
  }
  void SetUniform4fv(const char *name, float *value) {
    GLint loc = getUniformLocation(name);
    glUniform4fv(loc, 1, value);
  }
  void SetUniform1i(const char *name, GLint value) {
    GLint loc = getUniformLocation(name);
    glUniform1i(loc, value);
  }
  void SetUniformMatrix4fv(const char *name, float *value) {
    GLint matloc = getUniformLocation(name);
    glUniformMatrix4fv(matloc, 1, GL_FALSE, value);
  }

  void SetAttributePointerf(const char *name, float *value) {
    GLint aloc = getAttributeLocation(name);
    glVertexAttribPointer(aloc, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float),
                          value);
    glEnableVertexAttribArray(aloc);

    // Disable VBO's (vertex buffer objects) for attributes.
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
  }

  GLuint programId() const { return programId_; }
  bool isOK() const { return linked_; }

private:
  std::unordered_map<std::string, GLint> m_uniformLocationCache;
  std::unordered_map<std::string, GLint> m_attributeLocationCache;
  GLuint programId_;
  bool linked_;
  GLint success;
  GLint linkSuccess;

  GLint m_attr_position = -1, m_attr_aPos = -1, m_attr_aUV = -1;
  GLint m_u_MVMatrix = -1, m_u_TransformMatrix = -1, m_u_color = -1;
  GLint m_u_uTex = -1, m_u_uViewPort = -1, m_u_uLineWidth = -1;
  GLint m_u_uBlendFactor = -1, m_u_circle_radius = -1;
  GLint m_u_circle_center = -1, m_u_circle_color = -1;
  GLint m_u_border_color = -1, m_u_border_width = -1;
  GLint m_u_ring_width = -1, m_u_sector_1 = -1, m_u_sector_2 = -1;
  GLint m_u_brightness = -1;

  void ResolveUniform(const char *name, GLint &slot) {
    slot = glGetUniformLocation(programId_, name);
    m_uniformLocationCache.emplace(name, slot);
  }

  GLint getUniformLocation(const char *name) {
    if (!strcmp(name, "MVMatrix")) return m_u_MVMatrix;
    if (!strcmp(name, "TransformMatrix")) return m_u_TransformMatrix;
    if (!strcmp(name, "color")) return m_u_color;
    if (!strcmp(name, "uTex")) return m_u_uTex;
    if (!strcmp(name, "uViewPort")) return m_u_uViewPort;
    if (!strcmp(name, "uLineWidth")) return m_u_uLineWidth;
    if (!strcmp(name, "uBlendFactor")) return m_u_uBlendFactor;
    if (!strcmp(name, "circle_radius")) return m_u_circle_radius;
    if (!strcmp(name, "circle_center")) return m_u_circle_center;
    if (!strcmp(name, "circle_color")) return m_u_circle_color;
    if (!strcmp(name, "border_color")) return m_u_border_color;
    if (!strcmp(name, "border_width")) return m_u_border_width;
    if (!strcmp(name, "ring_width")) return m_u_ring_width;
    if (!strcmp(name, "sector_1")) return m_u_sector_1;
    if (!strcmp(name, "sector_2")) return m_u_sector_2;
    if (!strcmp(name, "brightness")) return m_u_brightness;
    auto it = m_uniformLocationCache.find(name);
    if (it != m_uniformLocationCache.end()) return it->second;
    GLint loc = glGetUniformLocation(programId_, name);
    m_uniformLocationCache.emplace(name, loc);
    return loc;
  }

  GLint getAttributeLocation(const char *name) {
    if (!strcmp(name, "position")) return m_attr_position;
    if (!strcmp(name, "aPos")) return m_attr_aPos;
    if (!strcmp(name, "aUV")) return m_attr_aUV;
    auto it = m_attributeLocationCache.find(name);
    if (it != m_attributeLocationCache.end()) return it->second;
    GLint loc = glGetAttribLocation(programId_, name);
    m_attributeLocationCache.emplace(name, loc);
    return loc;
  }
};

bool loadShaders(int index = 0);
void reConfigureShaders(int index = 0);
void unloadShaders();

GLShaderProgram *GetStaticTriShader();

#endif  // SHADERS_H_
