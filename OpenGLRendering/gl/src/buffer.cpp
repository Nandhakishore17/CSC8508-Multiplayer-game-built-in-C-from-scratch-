#include "gl/ogl-logger.hpp"
#include <gl/buffer.hpp>

namespace {
  /// <summary>
  /// Bit mask for the persistent mapping bit in a pointer.
  /// Since only the lower 48 bits are used for addressing, the topmost bits are
  /// safe to use as flags (so long as they are cleared before being
  /// dereferenced).
  /// </summary>
  constexpr intptr_t PERSISTENT_MAP_BIT = 1LL << 63L;

  /// <summary>
  /// Returns the given pointer with the persistent (topmost) bit set.
  /// The returned pointer MUST NOT be dereferenced directly.
  /// </summary>
  /// <param name="ptr">In ptr</param>
  /// <returns>In ptr with the persistent (topmost) bit set</returns>
  inline void* setPersistentBit(void* ptr) {
    intptr_t iptr = reinterpret_cast<intptr_t>(ptr);
    iptr |= PERSISTENT_MAP_BIT;
    return reinterpret_cast<void*>(iptr);
  }

  /// <summary>
  /// Returns the given pointer with the persistent (topmost) bit cleared.
  /// The returned pointer is safe (in regards to the persistent bit) to
  /// dereference.
  /// </summary>
  /// <param name="ptr">In ptr</param>
  /// <returns>In ptr with the persistent (topmost) bit cleared.</returns>
  inline void* clearPersistentBit(void* ptr) {
    intptr_t iptr = reinterpret_cast<intptr_t>(ptr);
    iptr &= ~PERSISTENT_MAP_BIT;
    return reinterpret_cast<void*>(iptr);
  }
} // namespace

namespace gl {

  Mapping::Mapping(gl::Buffer* buffer, void* ptr, GLuint size, bool persistent)
      : buffer(buffer), ptr(ptr), m_size(size) {
    if (persistent) {
      this->ptr = setPersistentBit(ptr);
    }
  }

  Mapping::~Mapping() {
    if (isValid() && !isPersistent()) {
      buffer->unmap();
    }
  }

  bool Mapping::unmap() {
    OGL_ASSERT(!isPersistent(), "Attempted to unmap a persistent mapping.");

    if (!isValid()) {
      OGL_WARN("Attempted to unmap an invalid mapping.");
      return false;
    }

    bool result = buffer->unmap();
    buffer = nullptr;
    ptr = nullptr;
    m_size = 0;
    return result;
  }

  bool Mapping::isValid() const {
    return clearPersistentBit(ptr) != nullptr && buffer != nullptr;
  }

  bool Mapping::isPersistent() const {
    return (reinterpret_cast<intptr_t>(ptr) & PERSISTENT_MAP_BIT) != 0;
  }

  void* Mapping::get() const { return clearPersistentBit(ptr); }
  Mapping::operator void*() const { return get(); }

  void Mapping::write(const void* data, GLuint length, GLuint offset) const {
    auto ptr = reinterpret_cast<char*>(get());
    OGL_ASSERT(data != nullptr,
               "Attempted to write null data to mapped buffer");

    OGL_ASSERT(ptr != nullptr, "Attempted to write to unmapped buffer");

    OGL_ASSERT(offset + length <= m_size,
               "Attempted to write beyond mapped range");

    char* dst = ptr + offset;
    memcpy(dst, data, length);
  }

  void gl::Buffer::storage(GLuint size, const void* data, UsageBitFlag flags) {
    OGL_ASSERT(m_size == 0,
               "Called storage on a buffer that already has storage.");
    OGL_ASSERT(size > 0, "Attempted to create a buffer with zero size.");

    OGL_TRACE("Creating buffer {} (id={}) with size {} and flags {}", m_label,
              m_id, size, flags);

    m_size = size;
    m_usage = flags;
    glNamedBufferStorage(m_id, size, data, flags);
  }

  Mapping gl::Buffer::map(MappingBitFlag flags, GLuint offset, GLuint length) {
    if (persistentMapping.has_value()) {
      return std::move(persistentMapping.value());
    }
    OGL_ASSERT(m_id != 0, "Attempted to map an uncreated buffer.");
    OGL_ASSERT(!persistentMapping.has_value(),
               "Attempted to map an already mapped buffer.");

    OGL_ASSERT(flags.has(Mapping::WRITE) || flags.has(Mapping::READ),
               "Attempted to create a mapping with no read or write access.");

    OGL_ASSERT(!flags.has(Mapping::PERSISTENT) ||
                   m_usage.has(Usage::PERSISTENT),
               "Attempted to create a persistent mapping on a non-persistent "
               "buffer.");
    OGL_ASSERT(
        !flags.has(Mapping::WRITE) || m_usage.has(Usage::WRITE),
        "Attempted to create a writable mapping on a non-writable buffer.");
    OGL_ASSERT(
        !flags.has(Mapping::READ) || m_usage.has(Usage::READ),
        "Attempted to create a readable mapping on a non-readable buffer.");
    OGL_ASSERT(
        !flags.has(Mapping::COHERENT) || m_usage.has(Usage::COHERENT),
        "Attempted to create a coherent mapping on a non-coherent buffer.");
    OGL_ASSERT(
        !flags.has(Mapping::COHERENT) || flags.has(Mapping::PERSISTENT),
        "Attempted to create a coherent mapping that is not persistent.");

    length = (length == ~0u) ? m_size : length;

    auto f = flags.as_underlying();

    OGL_TRACE("Mapping buffer {} (id={}, offset={}, length={}, {} {:b})",
              m_label, m_id, offset, length, flags, f);

    auto ptr = glMapNamedBufferRange(m_id, offset, length, f);

    gl::Mapping map{this, static_cast<uint8_t*>(ptr) + offset, length,
                    flags.has(Mapping::PERSISTENT)};

    if (flags.has(Mapping::PERSISTENT)) {
      persistentMapping = {this, static_cast<uint8_t*>(ptr), m_size,
                           flags.has(Mapping::PERSISTENT)};
      m_mappingFlags = flags;
    }

    return map;
  }

  inline bool gl::Buffer::unmap() {
    OGL_ASSERT(m_id != 0, "Attempted to unmap an uncreated buffer")
    OGL_TRACE("Unmapping buffer {} (id={})", m_label, m_id);
    return glUnmapNamedBuffer(m_id);
  }

  void gl::Buffer::flush(GLuint length, GLuint offset) const {
    OGL_ASSERT(m_id != 0, "Attempted to flush an uncreated buffer")
    OGL_TRACE("Flushing buffer {} (id={}, offset={}, length={})", m_label, m_id,
              offset, length);
    glFlushMappedNamedBufferRange(m_id, offset, length);
  }

  void gl::Buffer::unbind(GLenum target) { glBindBuffer(target, 0); }

  void gl::Buffer::label(std::string name) {
    glObjectLabel(GL_BUFFER, m_id, static_cast<GLsizei>(name.size()),
                  name.c_str());
    m_label = std::move(name);
  }

  void gl::Buffer::copyTo(const gl::Buffer& target, GLuint readOffset,
                          GLuint writeOffset, GLuint size) const {
    glCopyNamedBufferSubData(m_id, target.m_id, readOffset, writeOffset, size);
  }

  void gl::Buffer::subData(GLuint offset, GLuint size, const void* data) const {
    glNamedBufferSubData(m_id, offset, size, data);
  }
} // namespace gl
