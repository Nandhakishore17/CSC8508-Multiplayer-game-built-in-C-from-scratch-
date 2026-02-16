/******************************************************************************
This file is part of the Newcastle OpenGL Tutorial Series

Author:Rich Davison
Contact:richgdavison@gmail.com
License: MIT (see LICENSE file at the top of the source tree)
*/////////////////////////////////////////////////////////////////////////////
#include "OGLRenderer.h"
#include "MshLoader.h"

#include "Mesh.h"
#include "OGLShader.h"
#include "gl/fence.hpp"

#include "imgui.h"
#include "imgui_impl_opengl3.h"
#include "imgui_impl_win32.h"

#ifndef NDEBUG
#include <filesystem>
#endif

#ifdef _WIN32
#include "Win32Window.h"

#include "glad/glad.h"
#include "glad/glad_wgl.h"

#include "gl/ogl-logger.hpp"

PFNWGLSWAPINTERVALEXTPROC wglSwapIntervalEXT = NULL;
#endif

using namespace NCL;
using namespace NCL::Rendering;

using std::string;

Rendering::SharedShader Renderer::LoadShader(const std::string& vertex,
                                             const std::string& fragment) {
  return std::make_shared<OGLShader>(vertex, fragment);
}

std::vector<Rendering::Mesh>
Renderer::LoadMeshes(const std::vector<std::string>& names) {
  std::vector<MeshData> meshData{};

  for (const auto& name : names) {
#ifndef NDEBUG
    std::filesystem::path path = name;

    auto ext = path.extension().string();

    OGL_ASSERT(ext != ".gltf" && ext != ".glb",
               "GLTF loading uses a different function, please use "
               "Renderer::LoadGltf for GLTF files! Failed to load mesh {}",
               name);

    OGL_ASSERT(ext == ".msh", "Unknown file extension {}. Failed to load {}",
               ext, name);
#endif

    MeshData m{};
    OGL_ASSERT(MshLoader::LoadMesh(name, m), "Failed to load mesh {}", name);

    meshData.emplace_back(std::move(m));
  }

  OGL_ASSERT(!meshData.empty(), "No valid meshes to load!");

  return LoadMeshes(meshData);
}

std::vector<Rendering::Mesh>
Renderer::LoadMeshes(const std::vector<MeshData>& meshData) {
  GLuint meshVerticesSize = 0;
  GLuint meshIndicesSize = 0;

  for (const auto& mesh : meshData) {
    meshVerticesSize +=
        mesh.GetVertexData().size() * sizeof(MeshData::SkinnedVertex);
    meshIndicesSize += mesh.GetIndexData().size() * sizeof(unsigned int);
  }

  if (meshVerticesSize == 0 || meshIndicesSize == 0) {
    OGL_ERROR("No valid meshes to load!");
    return {};
  }

  GLuint requiredVertexBufferSize = meshVerticesSize + buffers.vertexEnd;
  GLuint requiredIndexBufferSize = meshIndicesSize + buffers.indexEnd;

  if (buffers.vertices.size() < requiredVertexBufferSize) {
    buffers.vertices.reallocate(requiredVertexBufferSize, true);
    vao.bindVertexBuffer(0, buffers.vertices.id(), 0,
                         sizeof(MeshData::SkinnedVertex));
  }
  if (buffers.indices.size() < requiredIndexBufferSize) {
    buffers.indices.reallocate(requiredIndexBufferSize, true);
    vao.bindIndexBuffer(buffers.indices.id());
  }

  std::vector<Mesh> meshes;
  meshes.reserve(meshData.size());

  OGL_DEBUG("Copying {} meshes to staging buffer", meshData.size());

  gl::Buffer stagingBuffer{meshVerticesSize + meshIndicesSize, nullptr,
                           gl::Buffer::Usage::WRITE |
                               gl::Buffer::Usage::DYNAMIC};
  stagingBuffer.label("Mesh Staging Buffer");

  {
    auto mapping = stagingBuffer.map(gl::Buffer::Mapping::WRITE |
                                     gl::Buffer::Mapping::INVALIDATE_BUFFER |
                                     gl::Buffer::Mapping::FLUSH_EXPLICIT);
    MeshData::SkinnedVertex* vertexMapping =
        mapping.as<MeshData::SkinnedVertex>();
    uint32_t* indexMapping = mapping.as<uint32_t>(meshVerticesSize);

    GLuint firstVertex = buffers.vertexEnd / sizeof(MeshData::SkinnedVertex);
    GLuint firstIndex = buffers.indexEnd / sizeof(uint32_t);

    for (const auto& data : meshData) {
      auto& vertices = data.GetVertexData();
      GLuint vSize = vertices.size() * sizeof(MeshData::SkinnedVertex);
      memcpy(vertexMapping, vertices.data(), vSize);

      auto& indices = data.GetIndexData();
      GLuint iSize = indices.size() * sizeof(unsigned int);
      memcpy(indexMapping, indices.data(), iSize);

      OGL_DEBUG("Copied mesh ({} [{}] vertices, {} [{}] indices) to staging "
                "buffer at "
                "offsets (vertex={}, index={})",
                vertices.size(), vSize, indices.size(), iSize, firstVertex,
                firstIndex);

      std::vector<Rendering::SubMesh> submeshes = data.GetSubMeshes();
      if (submeshes.empty()) {
        submeshes.emplace_back(0, indices.size());
      }

      meshes.emplace_back(firstVertex, firstIndex, std::move(submeshes));

      vertexMapping += vertices.size();
      indexMapping += indices.size();

      firstVertex += vertices.size();
      firstIndex += indices.size();
    }

    OGL_ASSERT(mapping.unmap(), "Failed to unmap staging buffer");
  }

  glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT | GL_CLIENT_MAPPED_BUFFER_BARRIER_BIT);
  gl::Fence fence{};
  fence.wait();

  stagingBuffer.copyTo(buffers.vertices, 0, buffers.vertexEnd,
                       meshVerticesSize);
  stagingBuffer.copyTo(buffers.indices, meshVerticesSize, buffers.indexEnd,
                       meshIndicesSize);
  fence.reset();
  fence.wait();

  buffers.vertexEnd += meshVerticesSize;
  buffers.indexEnd += meshIndicesSize;

  return meshes;
}

namespace {
  void processNode(const std::shared_ptr<GLTFNode>& node,
                   const std::vector<Mesh>& meshes,
                   LoadedGLTFNode& loadedNode) {
    loadedNode.mesh = node->mesh != ~0u ? std::make_optional(meshes[node->mesh])
                                        : std::nullopt;
    loadedNode.material =
        node->material != ~0u ? std::make_optional(Material{}) : std::nullopt;
    loadedNode.localMatrix = node->localMatrix;

    for (const auto& child : node->children) {
      loadedNode.children.emplace_back();
      processNode(child, meshes, loadedNode.children.back());
    }
  }
} // namespace

LoadedGLTFScene Renderer::LoadGltf(const std::string& filename) {
  LoadedGLTFScene scene;

  GLTFScene rawScene;
  OGL_ASSERT(GLTFLoader::Load(filename, rawScene),
             "Failed to load GLTF scene {}", filename);

  auto meshes = LoadMeshes(rawScene.meshes);

  for (const auto& rootNode : rawScene.rootNodes) {
    scene.nodes.emplace_back();
    processNode(rootNode, meshes, scene.nodes.back());
  }

  return scene;
}

std::vector<uint32_t> Renderer::LoadMaterialLayers(
    const std::vector<GLTFMaterialLayer>& materialLayers) {
  std::vector<uint32_t> indices;
  indices.reserve(materialLayers.size());

  GLuint materialSize = materialLayers.size() * sizeof(MaterialData);

  GLuint requiredMaterialBufferSize = materialSize + buffers.materialEnd;

  if (buffers.materials.size() < requiredMaterialBufferSize)
    buffers.materials.reallocate(requiredMaterialBufferSize, true);

  gl::Buffer stagingBuffer{materialSize, nullptr,
                           gl::Buffer::Usage::WRITE |
                               gl::Buffer::Usage::DYNAMIC};
  {
    gl::Mapping mapping = stagingBuffer.map(gl::Buffer::Mapping::WRITE);
    MaterialData* m = mapping.as<MaterialData>();

    uint32_t index = buffers.materialEnd / sizeof(MaterialData);

    for (const auto& layer : materialLayers) {
      m->albedo = layer.albedo ? layer.albedo->GetIndex() : ~0u;
      m->bump = layer.bump ? layer.bump->GetIndex() : ~0u;
      m->emission = layer.emission ? layer.emission->GetIndex() : ~0u;
      m->metallic = layer.metallic ? layer.metallic->GetIndex() : ~0u;

      m->albedoColour = layer.albedoColour;
      m->emissionColour = layer.emissionColour;
      m->metallicFactor = layer.metallicFactor;
      m->roughnessFactor = layer.roughnessFactor;
      m->alphaCutoff = layer.alphaCutoff;

      ++m;

      indices.emplace_back(index++);
    }
  }

  stagingBuffer.copyTo(buffers.materials, 0, buffers.materialEnd, materialSize);

  buffers.materialEnd += materialSize;

  return indices;
}

#ifdef OPENGL_DEBUGGING
static void APIENTRY DebugCallback(GLenum source, GLenum type, GLuint id,
                                   GLenum severity, GLsizei length,
                                   const GLchar* message,
                                   const void* userParam);
#endif;

Renderer::Renderer(Window& w, NCL::Scene& scene,
                   const RendererResourceInfo& info)
    : RendererBase(w, scene) {
  initState = false;
#ifdef _WIN32
  InitWithWin32(w);
#endif

  // Make coords more DX like. (0, 0) is top left instead of bottom left, and
  // depth is 0 to 1, not -1 to 1
  glClipControl(GL_UPPER_LEFT, GL_ZERO_TO_ONE);

  windowSize = w.GetScreenSize();

  buffers.vertices.init();
  buffers.indices.init();
  buffers.textures.init();
  buffers.materials.init();

  buffers.vertices.storage(sizeof(MeshData::SkinnedVertex) * 1'000);
  buffers.indices.storage(sizeof(unsigned int) * 3'000);
  buffers.textures.storage(sizeof(uint64_t) * 1'000);
  buffers.materials.storage(sizeof(MaterialData) * 500);

  buffers.vertices.label("Vertex Buffer");
  buffers.indices.label("Index Buffer");
  buffers.textures.label("Texture Buffer");
  buffers.materials.label("Material Buffer");

  GLTFLoader::SetTextureConstructionFunction(
      [this](const std::string& str) { return LoadTexture(str); });

  defaultShader = std::static_pointer_cast<OGLShader>(
      LoadShader("default.vert.glsl", "default.frag.glsl"));

  OGL_ASSERT(defaultShader->isValid(), "Failed to load default shader!");

  // Skybox setup
  skyboxShader = std::static_pointer_cast<OGLShader>(
      LoadShader("skybox.vert.glsl", "skybox.frag.glsl"));

  skyboxCubemap = OGLTexture::LoadCubemap(
      "Cubemap/skyrender0001.png",  // +X right
      "Cubemap/skyrender0002.png",  // -X left
      "Cubemap/skyrender0003.png",  // +Y up
      "Cubemap/skyrender0004.png",  // -Y down
      "Cubemap/skyrender0005.png",  // +Z front
      "Cubemap/skyrender0006.png"); // -Z back

  {
    // clang-format off
    float skyboxVertices[] = {
      -1.0f,  1.0f, -1.0f,  -1.0f, -1.0f, -1.0f,   1.0f, -1.0f, -1.0f,
       1.0f, -1.0f, -1.0f,   1.0f,  1.0f, -1.0f,  -1.0f,  1.0f, -1.0f,
      -1.0f, -1.0f,  1.0f,  -1.0f, -1.0f, -1.0f,  -1.0f,  1.0f, -1.0f,
      -1.0f,  1.0f, -1.0f,  -1.0f,  1.0f,  1.0f,  -1.0f, -1.0f,  1.0f,
       1.0f, -1.0f, -1.0f,   1.0f, -1.0f,  1.0f,   1.0f,  1.0f,  1.0f,
       1.0f,  1.0f,  1.0f,   1.0f,  1.0f, -1.0f,   1.0f, -1.0f, -1.0f,
      -1.0f, -1.0f,  1.0f,  -1.0f,  1.0f,  1.0f,   1.0f,  1.0f,  1.0f,
       1.0f,  1.0f,  1.0f,   1.0f, -1.0f,  1.0f,  -1.0f, -1.0f,  1.0f,
      -1.0f,  1.0f, -1.0f,   1.0f,  1.0f, -1.0f,   1.0f,  1.0f,  1.0f,
       1.0f,  1.0f,  1.0f,  -1.0f,  1.0f,  1.0f,  -1.0f,  1.0f, -1.0f,
      -1.0f, -1.0f, -1.0f,  -1.0f, -1.0f,  1.0f,   1.0f, -1.0f, -1.0f,
       1.0f, -1.0f, -1.0f,  -1.0f, -1.0f,  1.0f,   1.0f, -1.0f,  1.0f
    };
    // clang-format on

    glGenVertexArrays(1, &skyboxVAO);
    glGenBuffers(1, &skyboxVBO);
    glBindVertexArray(skyboxVAO);
    glBindBuffer(GL_ARRAY_BUFFER, skyboxVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(skyboxVertices), skyboxVertices, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
    glBindVertexArray(0);
  }

  vao.init();
  vao.bindIndexBuffer(buffers.indices.id());
  vao.bindVertexBuffer(0, buffers.vertices.id(), 0,
                       sizeof(MeshData::SkinnedVertex));
  vao.attribFormat(0, 3, GL_FLOAT, GL_FALSE,
                   offsetof(MeshData::SkinnedVertex, position), 0);
  vao.attribFormat(1, 1, GL_FLOAT, GL_FALSE,
                   offsetof(MeshData::SkinnedVertex, u), 0);
  vao.attribFormat(2, 4, GL_FLOAT, GL_FALSE,
                   offsetof(MeshData::SkinnedVertex, colour), 0);
  vao.attribFormat(3, 3, GL_FLOAT, GL_FALSE,
                   offsetof(MeshData::SkinnedVertex, normal), 0);
  vao.attribFormat(4, 1, GL_FLOAT, GL_FALSE,
                   offsetof(MeshData::SkinnedVertex, v), 0);
  vao.attribFormat(5, 4, GL_FLOAT, GL_FALSE,
                   offsetof(MeshData::SkinnedVertex, tangent), 0);
  vao.attribFormat(6, 4, GL_FLOAT, GL_FALSE,
                   offsetof(MeshData::SkinnedVertex, skinWeight), 0);
  vao.attribFormat(7, 4, GL_INT, GL_FALSE,
                   offsetof(MeshData::SkinnedVertex, skinIndex), 0);

  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGuiIO& io = ImGui::GetIO();
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
  ImGui::StyleColorsDark();

#ifdef _WIN32
  Win32Code::Win32Window* win32Window = (Win32Code::Win32Window*)&w;
  ImGui_ImplWin32_Init(win32Window->GetHandle());
#endif
  ImGui_ImplOpenGL3_Init("#version 460");
}

Renderer::~Renderer() {
  if (skyboxVAO) glDeleteVertexArrays(1, &skyboxVAO);
  if (skyboxVBO) glDeleteBuffers(1, &skyboxVBO);
  ImGui_ImplOpenGL3_Shutdown();
#ifdef _WIN32
  ImGui_ImplWin32_Shutdown();
#endif
  ImGui::DestroyContext();
#ifdef _WIN32
  DestroyWithWin32();
#endif
}

void Renderer::OnWindowResize(int w, int h) {
  windowSize = Vector2i(w, h);

  glViewport(0, 0, windowSize.x, windowSize.y);
}

#ifdef _WIN32
void Renderer::InitWithWin32(Window& w) {
  OGL_TRACE("Initializing OGL for Windows32");
  Win32Code::Win32Window* realWindow = (Win32Code::Win32Window*)&w;

  if (!(deviceContext = GetDC(realWindow->GetHandle()))) {
    OGL_CRITICAL("Failed to create window");
    return;
  }

  // A pixel format descriptor is a struct that tells the Windows OS what type
  // of front / back buffers we want to create etc
  PIXELFORMATDESCRIPTOR pfd;
  memset(&pfd, 0, sizeof(PIXELFORMATDESCRIPTOR));

  pfd.nSize = sizeof(PIXELFORMATDESCRIPTOR);
  pfd.nVersion = 1;
  pfd.dwFlags =
      PFD_DOUBLEBUFFER | PFD_SUPPORT_OPENGL |
      PFD_DRAW_TO_WINDOW; // It must be double buffered, it must support
                          // OGL(!), and it must allow us to draw to it...
  pfd.iPixelType =
      PFD_TYPE_RGBA;    // We want our front / back buffer to have 4 channels!
  pfd.cColorBits = 32;  // 4 channels of 8 bits each!
  pfd.cDepthBits = 24;  // 24 bit depth buffer
  pfd.cStencilBits = 8; // plus an 8 bit stencil buffer
  pfd.iLayerType = PFD_MAIN_PLANE;

  GLuint PixelFormat;
  if (!(PixelFormat = ChoosePixelFormat(
            deviceContext,
            &pfd))) { // Did Windows Find A Matching Pixel Format for our PFD?
    OGL_CRITICAL("Failed to choose a pixel foramt");
    return;
  }

  if (!SetPixelFormat(deviceContext, PixelFormat,
                      &pfd)) { // Are We Able To Set The Pixel Format?
    OGL_CRITICAL("Failed to set pixel format");
    return;
  }

  HGLRC tempContext; // We need a temporary OpenGL context to check for
                     // OpenGL 3.2 compatibility...stupid!!!
  if (!(tempContext = wglCreateContext(
            deviceContext))) { // Are We Able To get the temporary context?
    OGL_CRITICAL("Cannot create a temporary context!");
    wglDeleteContext(tempContext);
    return;
  }

  if (!wglMakeCurrent(deviceContext,
                      tempContext)) { // Try To Activate The Rendering Context
    OGL_CRITICAL("Failed to set a temporary context");
    wglDeleteContext(tempContext);
    return;
  }
  if (!gladLoadGL()) {
    OGL_CRITICAL("Failed to init glad");
    return;
  }
  // Now we have a temporary context, we can find out if we support OGL 4.x
  char* ver =
      (char*)glGetString(GL_VERSION); // ver must equal "4.1.0" (or greater!)
  int major = ver[0] - '0'; // casts the 'correct' major version integer from
                            // our version string
  int minor = ver[2] - '0'; // casts the 'correct' minor version integer from
                            // our version string

  if (major < 4) { // Graphics hardware does not support OGL 4! Erk...
    OGL_CRITICAL("Device does not support OpenGL 4.x!");
    wglDeleteContext(tempContext);
    return;
  }

  if (major == 4 &&
      minor < 6) { // Graphics hardware does not support ENOUGH of OGL 4! Erk...
    OGL_CRITICAL("Device does not support at least OpenGL 4.6!");
    wglDeleteContext(tempContext);
    return;
  }
  // We do support OGL 4! Let's set it up...

  OGL_TRACE("Found OpenGL {}.{}", major, minor);

  int attribs[] = {
      WGL_CONTEXT_MAJOR_VERSION_ARB,
      major,
      WGL_CONTEXT_MINOR_VERSION_ARB,
      minor,
      WGL_CONTEXT_FLAGS_ARB,
      WGL_CONTEXT_FORWARD_COMPATIBLE_BIT_ARB
#ifndef NDEBUG
          | WGL_CONTEXT_DEBUG_BIT_ARB
#endif // No deprecated stuff!! DIE DIE DIE glBegin!!!!
      ,
      WGL_CONTEXT_PROFILE_MASK_ARB,
      WGL_CONTEXT_CORE_PROFILE_BIT_ARB,
      0 // That's enough attributes...
  };

  // Everywhere else in the Renderers, we use function pointers provided by
  // GLEW...but we can't initialise GLEW yet! So we have to use the 'Wiggle'
  // API to get a pointer to the function that will create our OpenGL 3.2
  // context...
  PFNWGLCREATECONTEXTATTRIBSARBPROC wglCreateContextAttribsARB =
      (PFNWGLCREATECONTEXTATTRIBSARBPROC)wglGetProcAddress(
          "wglCreateContextAttribsARB");
  renderContext = wglCreateContextAttribsARB(deviceContext, 0, attribs);

  // Check for the context, and try to make it the current rendering context
  if (!renderContext || !wglMakeCurrent(deviceContext, renderContext)) {
    OGL_CRITICAL("Failed to setup OpenGL context");
    wglDeleteContext(renderContext);
    wglDeleteContext(tempContext);
    return;
  }

  wglDeleteContext(tempContext); // We don't need the temporary context any
                                 // more!

  OGL_DEBUG("Initialised OpenGL {}.{}", major, minor);

  glEnable(GL_FRAMEBUFFER_SRGB);

#ifdef OPENGL_DEBUGGING
  glDebugMessageCallback(DebugCallback, NULL);
  glDebugMessageControl(GL_DONT_CARE, GL_DONT_CARE,
                        GL_DEBUG_SEVERITY_NOTIFICATION, 0, nullptr, GL_FALSE);
  glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
#endif

  // If we get this far, everything's going well!
  initState = true;

  wglSwapIntervalEXT =
      (PFNWGLSWAPINTERVALEXTPROC)wglGetProcAddress("wglSwapIntervalEXT");

  OGL_DEBUG("Created OGL Renderer for Win32");
}

void Renderer::DestroyWithWin32() { wglDeleteContext(renderContext); }

bool Renderer::SetVerticalSync(VerticalSyncState s) {
  if (!wglSwapIntervalEXT) {
    return false;
  }
  GLuint state;

  switch (s) {
  case VerticalSyncState::VSync_OFF:
    state = 0;
    break;
  case VerticalSyncState::VSync_ON:
    state = 1;
    break;
  case VerticalSyncState::VSync_ADAPTIVE:
    state = -1;
    break;
  }

  return wglSwapIntervalEXT(state);
}
#endif

#ifdef OPENGL_DEBUGGING
static void APIENTRY DebugCallback(GLenum source, GLenum type, GLuint id,
                                   GLenum severity, GLsizei length,
                                   const GLchar* message,
                                   const void* userParam) {
  string sourceName;
  string typeName;
  string severityName;

  switch (source) {
  case GL_DEBUG_SOURCE_API:
    sourceName = "GL";
    break;
  case GL_DEBUG_SOURCE_WINDOW_SYSTEM:
    sourceName = "Window System";
    break;
  case GL_DEBUG_SOURCE_SHADER_COMPILER:
    sourceName = "Source(Shader Compiler)";
    break;
  case GL_DEBUG_SOURCE_THIRD_PARTY:
    sourceName = "Source(Third Party)";
    break;
  case GL_DEBUG_SOURCE_APPLICATION:
    sourceName = "Source(Application)";
    break;
  case GL_DEBUG_SOURCE_OTHER:
    sourceName = "Source(Other)";
    break;
  }

  switch (severity) {
  case GL_DEBUG_SEVERITY_HIGH:
    severityName = "High";
    break;
  case GL_DEBUG_SEVERITY_MEDIUM:
    severityName = "Medium";
    break;
  case GL_DEBUG_SEVERITY_LOW:
    severityName = "Low";
    break;
  }

  switch (type) {
  case GL_DEBUG_TYPE_ERROR:
    OGL_ERROR("[{}, ({})]: {}", sourceName, severityName, message);
    break;
  case GL_DEBUG_TYPE_DEPRECATED_BEHAVIOR:
    OGL_WARN("Deprecated [{}, ({})]: {}", sourceName, severityName, message);
    break;
  case GL_DEBUG_TYPE_UNDEFINED_BEHAVIOR:
    OGL_ERROR("UB [{}, ({})]: {}", sourceName, severityName, message);
    break;
  case GL_DEBUG_TYPE_PORTABILITY:
    OGL_DEBUG("Port [{}, ({})]: {}", sourceName, severityName, message);
    break;
  case GL_DEBUG_TYPE_PERFORMANCE:
    OGL_WARN("Perf [{}, ({})]: {}", sourceName, severityName, message);
    break;
  case GL_DEBUG_TYPE_OTHER:
    OGL_DEBUG("Other [{}, ({})]: {}", sourceName, severityName, message);
    break;
  default:
    break;
  }
}
#endif

/////

OGLDebugScope::OGLDebugScope(const std::string& scope) {
  glPushDebugGroup(GL_DEBUG_SOURCE_APPLICATION, 0, scope.length(),
                   scope.c_str());
}
OGLDebugScope::~OGLDebugScope() { glPopDebugGroup(); }
