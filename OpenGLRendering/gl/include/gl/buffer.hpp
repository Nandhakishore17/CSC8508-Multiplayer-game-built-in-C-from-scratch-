#pragma once

#include "bitflag.hpp"
#include "gl/ogl-logger.hpp"
#include <gl/id.hpp>
#include <glad/glad.h>
#include <spdlog/fmt/bundled/format.h>
#include <spdlog/fmt/bundled/ranges.h>

namespace gl {
  class Buffer;

  class Mapping {
    gl::Buffer* buffer = nullptr;
    void* ptr = nullptr;
    GLuint m_size = 0;

  public:
    Mapping() = default;
    Mapping(gl::Buffer* buffer, void* ptr, GLuint size = 0,
            bool persistent = false);
    ~Mapping();

    Mapping(const Mapping&) = delete;
    Mapping& operator=(const Mapping&) = delete;
    inline Mapping(Mapping&& o) noexcept
        : buffer(o.buffer), ptr(o.ptr), m_size(o.m_size) {
      o.buffer = nullptr;
      o.ptr = nullptr;
      o.m_size = 0;
    }
    inline Mapping& operator=(Mapping&& o) noexcept {
      if (this != &o) {
        buffer = o.buffer;
        ptr = o.ptr;
        m_size = o.m_size;
        o.buffer = nullptr;
        o.ptr = nullptr;
        o.m_size = 0;
      }
      return *this;
    }

    bool unmap();

    void release() {
      buffer = nullptr;
      ptr = nullptr;
      m_size = 0;
    }

    [[nodiscard]] bool isValid() const;

    operator bool() const { return isValid(); }
    explicit operator void*() const;
    [[nodiscard]] void* get() const;

    template <typename T> [[nodiscard]] T* as(GLuint byteOffset = 0) const {
      return static_cast<T*>(
          static_cast<void*>(static_cast<uint8_t*>(get()) + byteOffset));
    }

    ptrdiff_t offsetOf(const void* element) const {
      uint8_t* ptr = static_cast<uint8_t*>(get());
      OGL_ASSERT(element >= ptr &&
                     element < static_cast<uint8_t*>(ptr) + m_size,
                 "Element is out of bounds of the mapping");

      return static_cast<const uint8_t*>(element) - ptr;
    }

    [[nodiscard]] bool isPersistent() const;
    void write(const void* data, GLuint length, GLuint offset = 0) const;
  };

  /// <summary>
  /// Generic buffer object.
  /// Stores the size of the buffer.
  /// </summary>
  class Buffer {

    // Weird overload for an uninit buffer
    explicit Buffer(double) {}

  public:
    constexpr inline static GLuint roundToAlignment(GLuint size,
                                                    GLuint alignment) {
#ifndef NDEBUG
      if (alignment == 0)
        throw std::invalid_argument("Alignment cannot be zero");
#endif

      return (size + alignment - 1) & ~(alignment - 1);
    }

    inline static Buffer uninitialized() { return Buffer(0.0); }
    void init() {
      OGL_ASSERT(m_id == 0, "Attempted to initialize a buffer more than once");
      glCreateBuffers(1, m_id);
    }

    [[nodiscard]] inline GLuint size() const { return m_size; }

    /// <summary>
    /// Buffer usage flags.
    /// </summary>
    enum class Usage : unsigned int {
      DEFAULT = 0,
      /// <summary>
      /// Allows the buffer to be read from CPU.
      /// </summary>
      READ = GL_MAP_READ_BIT,
      /// <summary>
      /// Allows the buffer to be written to by CPU.
      /// </summary>
      WRITE = GL_MAP_WRITE_BIT,
      /// <summary>
      /// Hint to use dynamic storage, allowing updates without needing a
      /// copy-buffer.
      /// </summary>
      DYNAMIC = GL_DYNAMIC_STORAGE_BIT,
      /// <summary>
      /// Allows the buffer to be used while being mapped.
      /// </summary>
      PERSISTENT = GL_MAP_PERSISTENT_BIT,
      /// <summary>
      /// Makes the driver keep the buffer coherent between CPU and GPU.
      /// </summary>
      COHERENT = GL_MAP_COHERENT_BIT,
      /// <summary>
      /// Makes the driver use clientside storage for the buffer.
      /// </summary>
      CLIENT_STORAGE = GL_CLIENT_STORAGE_BIT
    };
    using UsageBitFlag = Bitflag<Usage>;

    /// <summary>
    /// Creates a new buffer handle. Buffer will have no storage.
    /// </summary>
    inline Buffer() { glCreateBuffers(1, m_id); }

    /// <summary>
    /// Creates a new buffer with the given storage size and flags.
    /// </summary>
    /// <param name="size">Size for the buffer.</param>
    /// <param name="data">Pointer to copy into the buffer from. Will not copy
    /// from nullptr.</param>
    /// <param name="usage">Buffer usage flags.</param>
    inline Buffer(GLuint size, const void* data = nullptr,
                  UsageBitFlag usage = Usage::DEFAULT)
        : Buffer() {
      storage(size, data, usage);
    }

    inline void reallocate(GLuint newsize, bool copyOldData = false) {
      OGL_ASSERT(m_id != 0, "Buffer must be initialized before reallocating");
      OGL_ASSERT(newsize > 0, "Buffer size must be greater than zero");

      OGL_TRACE("Reallocating buffer {} [{}] ({} bytes) to new size {} bytes",
                m_id, m_label, m_size, newsize);

      GLuint oldId = m_id;
      glCreateBuffers(1, m_id);

      if (!m_label.empty())
        glObjectLabel(GL_BUFFER, m_id, static_cast<GLsizei>(m_label.size()),
                      m_label.c_str());

      glNamedBufferStorage(m_id, newsize, nullptr, m_usage);

      if (copyOldData) {
        OGL_TRACE("Copying buffer data to new buffer. {}->{} ({})", m_size,
                  newsize, std::min(m_size, newsize));
        glCopyNamedBufferSubData(oldId, m_id, 0, 0, std::min(m_size, newsize));
      }

      if (persistentMapping) {
        OGL_TRACE(
            "Recreating persistent mapping for buffer with new size {} bytes",
            newsize);
        persistentMapping->release();
        persistentMapping = std::nullopt;
        persistentMapping = map(m_mappingFlags, 0, newsize);
      }

      m_size = newsize;
      glDeleteBuffers(1, &oldId);
    }

    [[nodiscard]] inline const std::optional<Mapping>& getMapping() const {
      return persistentMapping;
    }

    /// <summary>
    /// Buffer mapping flags.
    /// Should not contain flags that were not used during buffer creation.
    /// </summary>
    enum class Mapping : unsigned int {
      /// <summary>
      /// Allow reading from the mapping.
      /// </summary>
      READ = GL_MAP_READ_BIT,
      /// <summary>
      /// Allow writing to the mapping.
      /// </summary>
      WRITE = GL_MAP_WRITE_BIT,
      /// <summary>
      /// Allows the buffer to be used while being mapped.
      /// </summary>
      PERSISTENT = GL_MAP_PERSISTENT_BIT,
      /// <summary>
      /// Keeps the buffer coherent between CPU and GPU.
      /// </summary>
      COHERENT = GL_MAP_COHERENT_BIT,
      /// <summary>
      /// Invalidates the buffer
      /// </summary>
      INVALIDATE_BUFFER = GL_MAP_INVALIDATE_BUFFER_BIT,
      /// <summary>
      /// Invalidates part of the buffer being mapped.
      /// </summary>
      INVALIDATE_RANGE = GL_MAP_INVALIDATE_RANGE_BIT,
      /// <summary>
      /// Allows the buffer to be flushed explicitly.
      /// </summary>
      FLUSH_EXPLICIT = GL_MAP_FLUSH_EXPLICIT_BIT,
      /// <summary>
      /// Disables implicit synchronization when mapping.
      /// </summary>
      UNSYNCHRONIZED = GL_MAP_UNSYNCHRONIZED_BIT
    };
    using MappingBitFlag = Bitflag<Mapping>;

    /// <summary>
    /// Check if the buffer is valid (has been created).
    /// </summary>
    /// <returns>True if the buffer references a valid buffer.</returns>
    [[nodiscard]] inline bool isValid() const { return m_id != 0; }

    /// <summary>
    /// Buffer destructor.
    /// Frees the buffer if the handle is valid.
    /// </summary>
    inline ~Buffer() {
      if (m_id != 0)
        glDeleteBuffers(1, m_id);
    }

    /// <summary>
    /// Give the buffer storage with given size, data and usage flags.
    /// MUST only be called ONCE per buffer.
    /// </summary>
    /// <param name="size">Size of the buffer</param>
    /// <param name="data">Pointer to data to write if not nullptr.</param>
    /// <param name="usage">Buffer usage flags.</param>
    void storage(GLuint size, const void* data = nullptr,
                 UsageBitFlag usage = Usage::DEFAULT);

    Buffer(const Buffer&) = delete;
    Buffer& operator=(const Buffer&) = delete;

    Buffer(Buffer&& other) noexcept {
      if (m_id != 0)
        glDeleteBuffers(1, m_id);

      m_id = std::move(other.m_id);
      other.m_id = gl::Id(0);
    }
    Buffer& operator=(Buffer&& other) noexcept {
      if (this != &other) {
        if (m_id != 0)
          glDeleteBuffers(1, m_id);
        m_id = std::move(other.m_id);
        other.m_id = gl::Id(0);
      }
      return *this;
    }

    /// <summary>
    /// Get the buffer handle.
    /// </summary>
    /// <returns>The buffer handle</returns>
    [[nodiscard]] inline const gl::Id& id() const { return m_id; }
    /// <summary>
    /// Unbind all buffers from the given target.
    /// </summary>
    /// <param name="target"></param>
    static void unbind(GLenum target);

    /// <summary>
    /// Create a mapping of the buffer with given flags, offset and length.
    /// </summary>
    /// <param name="flags">Flags to use when mapping the buffer.</param>
    /// <param name="offset">Offset into the buffer to map. Defaults to
    /// 0.</param> <param name="length">Size of the buffer to map. Defaults to
    /// max.</param> <returns></returns>
    gl::Mapping map(MappingBitFlag flags, GLuint offset = 0,
                    GLuint length = ~0u);
    /// <summary>
    /// Unmaps the buffer.
    /// </summary>
    bool unmap();

    void flush(GLuint size, GLuint offset = 0) const;

    /// <summary>
    /// Set the debug label of this buffer.
    /// </summary>
    /// <param name="name">Name to give the buffer.</param>
    void label(std::string name);

    /// <summary>
    /// Write data from one buffer to another.
    /// Allows for writes to an immutable buffer.
    /// </summary>
    /// <param name="target">Buffer to write to</param>
    /// <param name="readOffset">Offset into this buffer to read from</param>
    /// <param name="writeOffset">Offset into the target buffer to write
    /// to</param> <param name="size">Size to copy over</param>
    void copyTo(const gl::Buffer& target, GLuint readOffset, GLuint writeOffset,
                GLuint size) const;

    /// <summary>
    /// Write to this buffer. Must have been created with
    /// gl::Buffer::Usage::DYNAMIC
    /// </summary>
    /// <param name="offset">Offset to write at</param>
    /// <param name="size">Size to write</param>
    /// <param name="data">Pointer to the data to write</param>
    void subData(GLuint offset, GLuint size, const void* data) const;

    enum class BasicTarget : unsigned long {
      ARRAY = GL_ARRAY_BUFFER,
      ATOMIC_COUNTER = GL_ATOMIC_COUNTER_BUFFER,
      COPY_READ = GL_COPY_READ_BUFFER,
      COPY_WRITE = GL_COPY_WRITE_BUFFER,
      DISPATCH_INDIRECT = GL_DISPATCH_INDIRECT_BUFFER,
      DRAW_INDIRECT = GL_DRAW_INDIRECT_BUFFER,
      ELEMENT_ARRAY = GL_ELEMENT_ARRAY_BUFFER,
      PIXEL_PACK = GL_PIXEL_PACK_BUFFER,
      PIXEL_UNPACK = GL_PIXEL_UNPACK_BUFFER,
      QUERY = GL_QUERY_BUFFER,
      SHADER_STORAGE = GL_SHADER_STORAGE_BUFFER,
      TEXTURE = GL_TEXTURE_BUFFER,
      TRANSFORM_FEEDBACK = GL_TRANSFORM_FEEDBACK_BUFFER,
    };

    using BasicTargetBitFlag = Bitflag<BasicTarget>;

    /// <summary>
    /// Bind the buffer to the given target.
    /// </summary>
    /// <param name="target">Target to bind to.</param>
    inline void bind(BasicTargetBitFlag target) const {
      glBindBuffer(target, m_id);
    }

    enum class StorageTarget {
      UNIFORM = GL_UNIFORM_BUFFER,
      STORAGE = GL_SHADER_STORAGE_BUFFER,
      ATOMIC_COUNTER = GL_ATOMIC_COUNTER_BUFFER
    };

    using StorageTargetBitFlag = Bitflag<StorageTarget>;

    /// <summary>
    /// Binds the entire buffer to the given target at the given index.
    /// </summary>
    /// <param name="target">Target to bind the buffer to.</param>
    /// <param name="index">Binding to bind the buffer at.</param>
    inline void bindBase(StorageTargetBitFlag target, GLuint index) const {
      glBindBufferBase(target, index, m_id);
    }
    /// <summary>
    /// Bind part of the buffer to the given target at the given index.
    /// </summary>
    /// <param name="target">Target to bind the buffer to.</param>
    /// <param name="index">Binding to bind the buffer at.</param>
    /// <param name="offset">Offset into the buffer. Must be a multiple of
    /// GL_UNIFORM_BUFFER_OFFSET_ALIGNMENT.</param>
    /// <param name="size">Size after
    /// the offset. Must be at least GL_UNIFORM_BLOCK_SIZE_DATA.</param>
    inline void bindRange(StorageTargetBitFlag target, GLuint index,
                          GLuint offset, GLuint size) const {
      glBindBufferRange(target, index, m_id, offset, size);
    }

  protected:
    gl::Id m_id = gl::Id(0);
    GLuint m_size = 0;
    UsageBitFlag m_usage = Usage::DEFAULT;
    std::string m_label;
    MappingBitFlag m_mappingFlags = MappingBitFlag(0);
    std::optional<gl::Mapping> persistentMapping = std::nullopt;
  };

  inline auto format_as(Bitflag<gl::Buffer::Usage> usage) {
    std::vector<std::string_view> flags;

    if (usage.has(gl::Buffer::Usage::READ))
      flags.emplace_back("READ");
    if (usage.has(gl::Buffer::Usage::WRITE))
      flags.emplace_back("WRITE");
    if (usage.has(gl::Buffer::Usage::DYNAMIC))
      flags.emplace_back("DYNAMIC");
    if (usage.has(gl::Buffer::Usage::PERSISTENT))
      flags.emplace_back("PERSISTENT");
    if (usage.has(gl::Buffer::Usage::COHERENT))
      flags.emplace_back("COHERENT");
    if (usage.has(gl::Buffer::Usage::CLIENT_STORAGE))
      flags.emplace_back("CLIENT_STORAGE");

    return fmt::format("{}", fmt::join(flags, " | "));
  }

  inline auto format_as(Bitflag<gl::Buffer::Mapping> mapping) {
    std::vector<std::string_view> flags;

    if (mapping.has(gl::Buffer::Mapping::READ))
      flags.emplace_back("READ");
    if (mapping.has(gl::Buffer::Mapping::WRITE))
      flags.emplace_back("WRITE");
    if (mapping.has(gl::Buffer::Mapping::PERSISTENT))
      flags.emplace_back("PERSISTENT");
    if (mapping.has(gl::Buffer::Mapping::COHERENT))
      flags.emplace_back("COHERENT");
    if (mapping.has(gl::Buffer::Mapping::INVALIDATE_BUFFER))
      flags.emplace_back("INVALIDATE_BUFFER");
    if (mapping.has(gl::Buffer::Mapping::INVALIDATE_RANGE))
      flags.emplace_back("INVALIDATE_RANGE");
    if (mapping.has(gl::Buffer::Mapping::FLUSH_EXPLICIT))
      flags.emplace_back("FLUSH_EXPLICIT");
    if (mapping.has(gl::Buffer::Mapping::UNSYNCHRONIZED))
      flags.emplace_back("UNSYNCHRONIZED");

    return fmt::format("{}", fmt::join(flags, " | "));
  }
} // namespace gl

DEFINE_BITFLAG_ENUM_OPERATORS(gl::Buffer::Usage)
DEFINE_BITFLAG_ENUM_OPERATORS(gl::Buffer::Mapping)
