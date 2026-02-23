#pragma once

#include <expected.hpp>
#include <gl/id.hpp>
#include <glad/glad.h>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace gl {
  /// <summary>
  /// RAII Shader object wrapper.
  /// Created from source or from file.
  /// </summary>
  class Shader {
    gl::Id m_id;

  public:
    enum Type {
      VERTEX = GL_VERTEX_SHADER,
      FRAGMENT = GL_FRAGMENT_SHADER,
      GEOMETRY = GL_GEOMETRY_SHADER,
      TESS_CONTROL = GL_TESS_CONTROL_SHADER,
      TESS_EVAL = GL_TESS_EVALUATION_SHADER,
      COMPUTE = GL_COMPUTE_SHADER
    };

    Shader() = default;
    Shader(Type type, GLuint id) : m_id(gl::Id(id)) {}
    ~Shader();

    Shader(const Shader&) = delete;
    Shader& operator=(const Shader&) = delete;
    Shader(Shader&& other) noexcept {
      if (m_id != 0)
        glDeleteShader(m_id);
      m_id = std::move(other.m_id);
      other.m_id = gl::Id(0);
    }
    Shader& operator=(Shader&& other) noexcept {
      if (this != &other) {
        if (m_id != 0)
          glDeleteShader(m_id);
        if (this != &other) {
          m_id = std::move(other.m_id);
          other.m_id = gl::Id(0);
        }
      }
      return *this;
    }

    const gl::Id& id() const { return m_id; }

    void label(std::string_view label) const {
      glObjectLabel(GL_SHADER, m_id, static_cast<GLsizei>(label.size()),
                    label.data());
    }

    /// <summary>
    /// Creates a shader from a string.
    /// </summary>
    /// <param name="str">Shader source</param>
    /// <param name="type">Shader type</param>
    /// <returns>Shader on successful read</returns>
    static std::optional<Shader> fromSource(std::string_view str, Type type);
  };

  /// <summary>
  /// RAII wrapper for a linked program.
  /// </summary>
  class Program {
    gl::Id m_id = gl::Id(0);

    /// <summary>
    /// Handles reading the link error log if linking failed.
    /// </summary>
    /// <param name="id">Program ID</param>
    /// <returns>If linking failed.</returns>
    static bool handleLinkFail(const GLuint id);

    Program(gl::Id&& id) : m_id(std::move(id)) {}

  public:
    explicit Program() = default;
    ~Program() {
      if (m_id != 0)
        glDeleteProgram(m_id);
    }

    Program(const Program&) = delete;
    Program& operator=(const Program&) = delete;

    Program(Program&& other) noexcept {
      if (m_id != 0)
        glDeleteProgram(m_id);
      m_id = std::move(other.m_id);
      other.m_id = gl::Id(0);
    }

    Program& operator=(Program&& other) noexcept {
      if (this != &other) {
        if (m_id != 0)
          glDeleteProgram(m_id);
        m_id = std::move(other.m_id);
        other.m_id = gl::Id(0);
      }
      return *this;
    }

    inline bool isValid() const { return m_id != 0; }
    inline GLuint id() const { return m_id; }

    void label(std::string_view label) const {
      glObjectLabel(GL_PROGRAM, m_id, static_cast<GLsizei>(label.size()),
                    label.data());
    }

    /// <summary>
    /// Creates a program from the given shaders.
    /// </summary>
    /// <param name="...shaders">List of shaders</param>
    /// <returns>Program on link success</returns>
    template <typename... Shaders>
      requires(std::is_same<Shaders, Shader>::value && ...)
    inline static std::optional<Program> create(Shaders&... shaders) {
      GLuint id = glCreateProgram();
      (glAttachShader(id, shaders.id()), ...);
      glLinkProgram(id);
      if (handleLinkFail(id)) {

        return std::nullopt;
      }
      return Program(gl::Id(id));
    }

    /// <summary>
    /// Creates a program from the given span of shaders.
    /// </summary>
    /// <param name="shaders">List of shaders</param>
    /// <returns>Program on link success</returns>
    inline static std::optional<Program> create(std::span<Shader>&& shaders) {
      GLuint id = glCreateProgram();
      for (const auto& shader : shaders) {
        glAttachShader(id, shader.id());
      }
      glLinkProgram(id);
      if (handleLinkFail(id)) {
        return std::nullopt;
      }
      return Program(gl::Id(id));
    }

    /// <summary>
    /// Binds the current program.
    /// </summary>
    void bind() const { glUseProgram(m_id); }

    void dispatchCompute(GLuint numGroupsX, GLuint numGroupsY,
                         GLuint numGroupsZ) const {
      glDispatchCompute(numGroupsX, numGroupsY, numGroupsZ);
    }
  };
} // namespace gl
