/******************************************************************************
This file is part of the Newcastle OpenGL Tutorial Series

Author:Rich Davison
Contact:richgdavison@gmail.com
License: MIT (see LICENSE file at the top of the source tree)
*/////////////////////////////////////////////////////////////////////////////
#include "MshLoader.h"
#include "OGLRenderer.h"

#include <array>

#include "Mesh.h"
#include "OGLShader.h"
#include "OGLTexture.h"
#include "Texture.h"
#include "gl/attribs.hpp"
#include "gl/fence.hpp"

#include "components/lights.hpp"
#include "gl/structs.hpp"
#include "gl/texture.hpp"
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

#include "components/camera.hpp"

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
  std::vector<::NCL::Rendering::MeshData> meshData{};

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

    ::NCL::Rendering::MeshData m{};
    auto loaded = MshLoader::LoadMesh(name, m);
    OGL_ASSERT(loaded, "Failed to load mesh {}", name);

    meshData.emplace_back(std::move(m));
  }

  OGL_ASSERT(!meshData.empty(), "No valid meshes to load!");

  return LoadMeshes(meshData);
}

components::Animation
Renderer::LoadAnimation(const Rendering::MeshData& meshData,
                        const Rendering::MeshAnimation& animation) {
  size_t jointCount = animation.GetJointCount() * animation.GetFrameCount();
  std::vector<Matrix4> joints(jointCount);

  auto& invBindPoses = meshData.GetInverseBindPose();

  for (size_t frame = 0; frame < animation.GetFrameCount(); ++frame) {
    auto frameData = animation.GetJointData(frame);

    for (size_t joint = 0; joint < animation.GetJointCount(); ++joint) {
      size_t idx = frame * animation.GetJointCount() + joint;

      joints[idx] = frameData[joint] * invBindPoses[joint];
    }
  }

  gl::Buffer stagingBuffer{static_cast<GLuint>(joints.size() * sizeof(Matrix4)),
                           joints.data()};

  GLuint jointsSize = joints.size() * sizeof(Matrix4);
  GLuint requiredJointBufferSize = jointsSize + buffers.jointEnd;
  if (buffers.joints.size() < requiredJointBufferSize) {
    buffers.joints.reallocate(requiredJointBufferSize, true);
  }
  stagingBuffer.copyTo(buffers.joints, 0, buffers.jointEnd, jointsSize);

  uint32_t jointOffset = buffers.jointEnd / sizeof(Matrix4);

  components::Animation anim{
      .jointOffset = jointOffset,
      .jointCount = static_cast<uint32_t>(animation.GetJointCount()),
      .frameCount = static_cast<uint32_t>(animation.GetFrameCount()),
      .frameRate = animation.GetFrameRate(),
  };

  buffers.jointEnd += jointsSize;
  return anim;
}

Rendering::Material
Renderer::LoadMaterial(const NCL::Rendering::MeshMaterial& mat) {
  const auto& materialLayers = mat.getLayers();
  std::vector<GLTFMaterialLayer> layers{materialLayers.size()};

  for (size_t i = 0; i < materialLayers.size(); ++i) {
    const auto& layer = materialLayers[i];
    auto& out = layers[i];
    if (!layer.albedoTexture.empty()) {
      out.albedo = LoadTexture(layer.albedoTexture);
    }
    if (!layer.bumpTexture.empty()) {
      out.bump = LoadTexture(layer.bumpTexture);
    }
    if (!layer.occlusionTexture.empty()) {
      out.occlusion = LoadTexture(layer.occlusionTexture);
    }
    if (!layer.emissionTexture.empty()) {
      out.emission = LoadTexture(layer.emissionTexture);
    }
    if (!layer.metallicTexture.empty()) {
      out.metallic = LoadTexture(layer.metallicTexture);
    }

    out.albedoColour = layer.albedoColour;
    out.emissionColour = layer.emissionColour;
    out.metallicFactor = layer.metallicFactor;
    out.roughnessFactor = layer.roughnessFactor;
    out.alphaCutoff = layer.alphaCutoff;
  }

  return Rendering::Material{LoadMaterialLayers(layers)};
}

std::vector<Rendering::Mesh>
Renderer::LoadMeshes(const std::vector<Rendering::MeshData>& meshData) {
  GLuint meshVerticesSize = 0;
  GLuint meshSkinSize = 0;
  GLuint meshIndicesSize = 0;
  GLuint meshDataSize = 0;

  for (const auto& mesh : meshData) {
    meshVerticesSize +=
        mesh.GetVertexData().size() * sizeof(Rendering::MeshData::Vertex);
    meshSkinSize +=
        mesh.GetSkinData().size() * sizeof(Rendering::MeshData::Skin);
    meshIndicesSize += mesh.GetIndexData().size() * sizeof(unsigned int);
    meshDataSize += mesh.GetSubMeshCount() * sizeof(MeshData);
  }

  if (meshVerticesSize == 0 || meshIndicesSize == 0 || meshDataSize == 0) {
    OGL_ERROR("No valid meshes to load! Verts: {}, Indicies:{}, Mesh Data: {}",
              meshVerticesSize / sizeof(Rendering::MeshData::Vertex),
              meshIndicesSize / sizeof(uint32_t),
              meshDataSize / sizeof(MeshData));
    return {};
  }

  GLuint requiredVertexBufferSize = meshVerticesSize + buffers.vertexEnd;
  GLuint requiredSkinBufferSize = meshSkinSize + buffers.skinDataEnd;
  GLuint requiredIndexBufferSize = meshIndicesSize + buffers.indexEnd;
  GLuint requiredMeshDataBufferSize = meshDataSize + buffers.meshDataEnd;

  if (buffers.vertices.size() < requiredVertexBufferSize) {
    buffers.vertices.reallocate(requiredVertexBufferSize, true);
    meshVao.bindVertexBuffer(0, buffers.vertices.id(), 0,
                             sizeof(::NCL::Rendering::MeshData::Vertex));
  }
  if (buffers.skinData.size() < requiredSkinBufferSize) {
    buffers.skinData.reallocate(requiredSkinBufferSize, true);
  }
  if (buffers.indices.size() < requiredIndexBufferSize) {
    buffers.indices.reallocate(requiredIndexBufferSize, true);
    meshVao.bindIndexBuffer(buffers.indices.id());
  }

  if (buffers.meshData.size() < requiredMeshDataBufferSize) {
    buffers.meshData.reallocate(requiredMeshDataBufferSize, true);
  }

  std::vector<Mesh> meshes;
  meshes.reserve(meshData.size());

  OGL_TRACE("Copying {} meshes to staging buffer", meshData.size());

  gl::Buffer stagingBuffer{meshVerticesSize + meshSkinSize + meshIndicesSize +
                               meshDataSize,
                           nullptr, gl::Buffer::Usage::WRITE};
  stagingBuffer.label("Mesh Staging Buffer");

  GLuint skinDataOffset = meshVerticesSize;
  GLuint indexDataOffset = meshVerticesSize + meshSkinSize;
  GLuint meshDataOffset = meshVerticesSize + meshSkinSize + meshIndicesSize;

  {
    auto mapping = stagingBuffer.map(gl::Buffer::Mapping::WRITE);
    ::NCL::Rendering::MeshData::Vertex* vertexMapping =
        mapping.as<Rendering::MeshData::Vertex>();
    ::NCL::Rendering::MeshData::Skin* skinMapping =
        mapping.as<Rendering::MeshData::Skin>(skinDataOffset);
    uint32_t* indexMapping = mapping.as<uint32_t>(indexDataOffset);
    MeshData* meshDataMapping = mapping.as<MeshData>(meshDataOffset);

    GLuint firstVertex =
        buffers.vertexEnd / sizeof(::NCL::Rendering::MeshData::Vertex);
    GLuint firstIndex = buffers.indexEnd / sizeof(uint32_t);

    GLuint skinIndex =
        buffers.skinDataEnd / sizeof(::NCL::Rendering::MeshData::Skin);

    GLuint submeshIndex = buffers.meshDataEnd / sizeof(MeshData);

    for (const auto& data : meshData) {
      auto& vertices = data.GetVertexData();
      GLuint vSize =
          vertices.size() * sizeof(::NCL::Rendering::MeshData::Vertex);
      memcpy(vertexMapping, vertices.data(), vSize);

      auto& skinData = data.GetSkinData();
      GLuint sSize = skinData.size() * sizeof(::NCL::Rendering::MeshData::Skin);
      if (sSize > 0) {
        memcpy(skinMapping, skinData.data(), sSize);
      }

      auto& indices = data.GetIndexData();
      GLuint iSize = indices.size() * sizeof(unsigned int);
      memcpy(indexMapping, indices.data(), iSize);

      OGL_TRACE("Copied mesh ({} [{}] vertices, {} [{}] indices) to staging "
                "buffer at "
                "offsets (vertex={}, index={})",
                vertices.size(), vSize, indices.size(), iSize, firstVertex,
                firstIndex);

      std::vector<Rendering::SubMesh> submeshes = data.GetSubMeshes();

      for (auto& submesh : submeshes) {
        submesh.index = submeshIndex++;
        MeshData d{
            .minBounds = submesh.minBounds,
            .indexCount = static_cast<uint32_t>(submesh.count),
            .maxBounds = submesh.maxBounds,
            .firstIndex = firstIndex + submesh.start,
            .firstVertex = firstVertex,
        };
        memcpy(meshDataMapping, &d, sizeof(MeshData));
        ++meshDataMapping;
      }

      vertexMapping += vertices.size();
      skinMapping += skinData.size();
      indexMapping += indices.size();

      Mesh mesh{
          .firstVertex = firstVertex,
          .firstIndex = firstIndex,
          .vertexCount = static_cast<uint32_t>(vertices.size()),
          .skinOffset = skinIndex,
          .subMeshes = std::move(submeshes),
      };
      meshes.emplace_back(mesh);

      firstVertex += vertices.size();
      firstIndex += indices.size();
      skinIndex += skinData.size();
    }
  }

  glMemoryBarrier(GL_CLIENT_MAPPED_BUFFER_BARRIER_BIT);

  stagingBuffer.copyTo(buffers.vertices, 0, buffers.vertexEnd,
                       meshVerticesSize);
  stagingBuffer.copyTo(buffers.skinData, skinDataOffset, buffers.skinDataEnd,
                       meshSkinSize);
  stagingBuffer.copyTo(buffers.indices, indexDataOffset, buffers.indexEnd,
                       meshIndicesSize);
  stagingBuffer.copyTo(buffers.meshData, meshDataOffset, buffers.meshDataEnd,
                       meshDataSize);

  gl::Fence f{};
  f.wait();

  buffers.vertexEnd += meshVerticesSize;
  buffers.skinDataEnd += meshSkinSize;
  buffers.indexEnd += meshIndicesSize;
  buffers.meshDataEnd += meshDataSize;

  return meshes;
}

namespace {
  void processNode(const std::shared_ptr<GLTFNode>& node,
                   const std::vector<Mesh>& meshes,
                   const std::vector<Material>& materials,
                   LoadedGLTFNode& loadedNode) {
    if (node->mesh != ~0u) {
      loadedNode.mesh = meshes[node->mesh];

      loadedNode.material = materials[node->mesh];
    }

    loadedNode.localMatrix = node->localMatrix;

    for (const auto& child : node->children) {
      loadedNode.children.emplace_back();
      processNode(child, meshes, materials, loadedNode.children.back());
    }
  }
} // namespace

LoadedGLTFScene Renderer::LoadGltf(const std::string& filename) {
  LoadedGLTFScene scene;

  GLTFScene rawScene;
  auto loaded = GLTFLoader::Load(filename, rawScene);
  OGL_ASSERT(loaded, "Failed to load GLTF scene {}", filename);

  auto meshes = LoadMeshes(rawScene.meshes);
  auto materialLayers = LoadMaterialLayers(rawScene.materialLayers);

  std::vector<Material> materials;
  materials.reserve(rawScene.materials.size());
  for (const Material& material : rawScene.materials) {
    Material mat = material;
    for (uint32_t& index : mat.indices) {
      index = materialLayers[index];
    }
    materials.emplace_back(std::move(mat));
  }

  OGL_ASSERT(meshes.size() == rawScene.meshes.size(),
             "Mesh count mismatch when loading GLTF scene {}", filename);

  for (const auto& rootNode : rawScene.rootNodes) {
    scene.nodes.emplace_back();
    processNode(rootNode, meshes, materials, scene.nodes.back());
  }

  return scene;
}

SharedTexture Renderer::LoadTexture(const std::string& name) {
  auto t = OGLTexture::TextureFromFile(name);

  OGL_ASSERT(t, "Failed to load texture {}", name);

  const auto& handle = t->getHandle();
  auto rawHandle = handle.handle();

  gl::Buffer staging{sizeof(gl::RawTextureHandle), &rawHandle};

  if (buffers.textures.size() <
      buffers.textureEnd + sizeof(gl::RawTextureHandle)) {
    buffers.textures.reallocate(
        buffers.textureEnd + (sizeof(gl::RawTextureHandle) * 10), true);
  }

  staging.copyTo(buffers.textures, 0, buffers.textureEnd,
                 sizeof(gl::RawTextureHandle));

  t->SetIndex(nextTextureIndex++);
  OGL_DEBUG("Loaded texture {}, with index {}, handle{}", name, t->GetIndex(),
            rawHandle);

  buffers.textureEnd += sizeof(gl::RawTextureHandle);

  auto rawPtr = t.release();
  std::shared_ptr tex = std::shared_ptr<OGLTexture>(rawPtr);
  loadedTextures.push_back(tex);
  return tex;
}

SharedTexture
Renderer::LoadCubemap(const std::string& right, const std::string& left,
                      const std::string& up, const std::string& down,
                      const std::string& front, const std::string& back) {
  auto t = OGLTexture::LoadCubemap(right, left, up, down, front, back);

  OGL_ASSERT(t, "Failed to load cubemap with files {}, {}, {}, {}, {}, {}",
             right, left, up, down, front, back);

  const auto& handle = t->getHandle();
  auto rawHandle = handle.handle();

  gl::Buffer staging{sizeof(gl::RawTextureHandle), &rawHandle};

  if (buffers.textures.size() <
      buffers.textureEnd + sizeof(gl::RawTextureHandle)) {
    buffers.textures.reallocate(
        buffers.textureEnd + (sizeof(gl::RawTextureHandle) * 10), true);
  }

  staging.copyTo(buffers.textures, 0, buffers.textureEnd,
                 sizeof(gl::RawTextureHandle));

  t->SetIndex(nextTextureIndex++);
  OGL_DEBUG("Loaded cubemap with index {}, handle {}, from files\n{}, {}, {}, "
            "{}, {}, {}",
            t->GetIndex(), rawHandle, right, left, up, down, front, back);

  buffers.textureEnd += sizeof(gl::RawTextureHandle);

  auto rawPtr = t.release();
  std::shared_ptr tex = std::shared_ptr<OGLTexture>(rawPtr);
  loadedTextures.push_back(tex);
  return tex;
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
      MaterialData data{};
      data.albedo = layer.albedo ? layer.albedo->GetIndex() : ~0u;
      data.bump = layer.bump ? layer.bump->GetIndex() : ~0u;
      data.emission = layer.emission ? layer.emission->GetIndex() : ~0u;
      data.metallic = layer.metallic ? layer.metallic->GetIndex() : ~0u;

      data.albedoColour = layer.albedoColour;
      data.emissionColour = layer.emissionColour;
      data.metallicFactor = layer.metallicFactor;
      data.roughnessFactor = layer.roughnessFactor;
      data.alphaCutoff = layer.alphaCutoff;

      *m = data;

      OGL_DEBUG("Loaded material layer (albedo={}, bump={}, emission={}, "
                "metallic={}, "
                "albedoColour={}, emissionColour={}, metallicFactor={}, "
                "roughnessFactor={}, alphaCutoff={}) with index {}",
                data.albedo, data.bump, data.emission, data.metallic,
                data.albedoColour, data.emissionColour, data.metallicFactor,
                data.roughnessFactor, data.alphaCutoff, index);

      ++m;

      indices.emplace_back(index++);
    }
  }

  glMemoryBarrier(GL_CLIENT_MAPPED_BUFFER_BARRIER_BIT);

  stagingBuffer.copyTo(buffers.materials, 0, buffers.materialEnd, materialSize);

  buffers.materialEnd += materialSize;

  return indices;
}

#ifdef OPENGL_DEBUGGING
static void APIENTRY DebugCallback(GLenum source, GLenum type, GLuint id,
                                   GLenum severity, GLsizei length,
                                   const GLchar* message,
                                   const void* userParam);
#endif

void Renderer::recreateGBuffer() {
  GBuffer gBuf{};
  gBuf.albedo.init();
  gBuf.normal.init();
  gBuf.emissionAo.init();
  gBuf.metallicRoughness.init();
  gBuf.depth.init();

  gBuf.albedo.label("GBuffer Albedo");
  gBuf.normal.label("GBuffer Normal");
  gBuf.emissionAo.label("GBuffer EmissionAo");
  gBuf.metallicRoughness.label("GBuffer MetallicRoughness");
  gBuf.depth.label("GBuffer Depth");

  gBuf.albedo.storage(1, GL_RGBA8, {windowSize.x, windowSize.y});
  gBuf.normal.storage(1, GL_RGB16F, {windowSize.x, windowSize.y});
  gBuf.emissionAo.storage(1, GL_RGBA8, {windowSize.x, windowSize.y});
  gBuf.metallicRoughness.storage(1, GL_RG8, {windowSize.x, windowSize.y});
  gBuf.depth.storage(1, GL_DEPTH_COMPONENT24, {windowSize.x, windowSize.y});

  gBuf.fbo.init();
  gBuf.fbo.label("GBuffer FBO");
  gBuf.fbo.attachTexture(GL_COLOR_ATTACHMENT0, gBuf.albedo);
  gBuf.fbo.attachTexture(GL_COLOR_ATTACHMENT1, gBuf.normal);
  gBuf.fbo.attachTexture(GL_COLOR_ATTACHMENT2, gBuf.emissionAo);
  gBuf.fbo.attachTexture(GL_COLOR_ATTACHMENT3, gBuf.metallicRoughness);
  gBuf.fbo.attachTexture(GL_DEPTH_ATTACHMENT, gBuf.depth);

  gBuf.fbo.drawBuffers(GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1,
                       GL_COLOR_ATTACHMENT2, GL_COLOR_ATTACHMENT3);

  gBuffer = std::move(gBuf);
}

void Renderer::recreateLightBuffer() {
  LightBuffer lBuf{};
  lBuf.diffuse.init();
  lBuf.specular.init();
  lBuf.fbo.init();

  lBuf.diffuse.label("Light Buffer Diffuse");
  lBuf.specular.label("Light Buffer Specular");
  lBuf.fbo.label("Light Buffer FBO");

  lBuf.diffuse.storage(1, GL_RGBA16F, {windowSize.x, windowSize.y});
  lBuf.specular.storage(1, GL_RGBA16F, {windowSize.x, windowSize.y});

  lBuf.fbo.attachTexture(GL_COLOR_ATTACHMENT0, lBuf.diffuse);
  lBuf.fbo.attachTexture(GL_COLOR_ATTACHMENT1, lBuf.specular);

  lBuf.fbo.drawBuffers(GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1);

  lightBuffer = std::move(lBuf);
}

void Renderer::recreatePostProcessBuffer() {
  std::array<TexFbo, 2> ppBufs{};
  for (size_t i = 0; i < ppBufs.size(); ++i) {
    ppBufs[i].texture.init();
    ppBufs[i].fbo.init();

    ppBufs[i].texture.label("Post Process Buffer Texture " + std::to_string(i));
    ppBufs[i].fbo.label("Post Process Buffer FBO " + std::to_string(i));

    ppBufs[i].texture.storage(1, GL_RGBA8, {windowSize.x, windowSize.y});

    ppBufs[i].fbo.attachTexture(GL_COLOR_ATTACHMENT0, ppBufs[i].texture);

    ppBufs[i].fbo.drawBuffers(GL_COLOR_ATTACHMENT0);
  }
  postProcessBuffers = std::move(ppBufs);

#ifndef NDEBUG

  TexFbo out{};
  out.texture.init();
  out.fbo.init();

  out.texture.label("Post Process Debug Buffer Texture");
  out.fbo.label("Post Process Debug Buffer FBO");
  out.texture.storage(1, GL_RGBA8, {windowSize.x, windowSize.y});
  out.fbo.attachTexture(GL_COLOR_ATTACHMENT0, out.texture);
  out.fbo.drawBuffers(GL_COLOR_ATTACHMENT0);

  finalOut = std::move(out);
#endif
}

void Renderer::recreateLightCombineBuffer() {
  TexFbo lBuf{};
  lBuf.texture.init();
  lBuf.fbo.init();

  lBuf.texture.label("Light Combine Buffer Texture");
  lBuf.fbo.label("Light Combine Buffer FBO");

  lBuf.texture.storage(1, GL_RGBA16F, {windowSize.x, windowSize.y});

  lBuf.fbo.attachTexture(GL_COLOR_ATTACHMENT0, lBuf.texture);

  lBuf.fbo.drawBuffers(GL_COLOR_ATTACHMENT0);

  lightCombineBuffer = std::move(lBuf);
}

void Renderer::recreateBloomMips() {
  Vector2 mipSize{static_cast<float>(windowSize.x),
                  static_cast<float>(windowSize.y)};
  Vector2i mipSizei = windowSize;
  bloomMips = {};
  for (size_t i = 0; i < bloomMips.size(); ++i) {
    auto& b = bloomMips[i];
    b.tf.texture.init();
    b.tf.fbo.init();

    b.tf.texture.label("Bloom Mip " + std::to_string(i));
    b.tf.fbo.label("Bloom Mip FBO " + std::to_string(i));

    mipSize *= 0.5f;
    mipSizei /= 2;

    b.size = mipSize;
    b.sizei = mipSizei;

    b.tf.texture.storage(1, GL_R11F_G11F_B10F, {b.sizei.x, b.sizei.y});
    b.tf.texture.setParameter(GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    b.tf.texture.setParameter(GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    b.tf.texture.setParameter(GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    b.tf.texture.setParameter(GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    b.tf.fbo.attachTexture(GL_COLOR_ATTACHMENT0, b.tf.texture);
    b.tf.fbo.drawBuffers(GL_COLOR_ATTACHMENT0);
  }
}

void Renderer::createShaders() {
  auto loadComputeShader = [this](const std::string& path,
                                  gl::Program& program) {
    std::string computeShaderSource{};
    auto read =
        Assets::ReadTextFile(Assets::SHADERDIR + path, computeShaderSource);
    OGL_ASSERT(read, "Failed to read compute shader file {}!", path);
    OGLShader::Preprocessor(computeShaderSource);
    auto res =
        gl::Shader::fromSource(computeShaderSource, gl::Shader::Type::COMPUTE);
    OGL_ASSERT(res.has_value(), "Failed to compile compute shader {}!", path);
    auto progRes = gl::Program::create(res.value());
    OGL_ASSERT(progRes.has_value(), "Failed to link compute shader {}!", path);
    program = std::move(progRes.value());
  };
  defaultShader = std::static_pointer_cast<OGLShader>(
      LoadShader("default.vert.glsl", "default.frag.glsl"));
  pointLightShader = std::static_pointer_cast<OGLShader>(LoadShader(
      "lighting/pointLight.vert.glsl", "lighting/pointLight.frag.glsl"));
  pointLightShadowShader =
      std::make_shared<OGLShader>("lighting/pointLightShadows.vert.glsl",
                                  "lighting/depth_to_linear.frag.glsl",
                                  "lighting/pointLightShadows.geom.glsl");
  lightCombineShader = std::static_pointer_cast<OGLShader>(
      LoadShader("fullscreen.vert.glsl", "lighting/combine.frag.glsl"));
  skyboxShader = std::static_pointer_cast<OGLShader>(
      LoadShader("fullscreen.vert.glsl", "skybox.frag.glsl"));
  downsampleShader = std::static_pointer_cast<OGLShader>(
      LoadShader("fullscreen.vert.glsl", "postprocess/downsample.frag.glsl"));
  upsampleShader = std::static_pointer_cast<OGLShader>(
      LoadShader("fullscreen.vert.glsl", "postprocess/upsample.frag.glsl"));
  bloomShader = std::static_pointer_cast<OGLShader>(
      LoadShader("fullscreen.vert.glsl", "postprocess/bloom.frag.glsl"));
  fxaaShader = std::static_pointer_cast<OGLShader>(
      LoadShader("fullscreen.vert.glsl", "postprocess/fxaa.frag.glsl"));

  OGL_ASSERT(defaultShader->isValid(), "Failed to load default shader!");
  OGL_ASSERT(pointLightShader->isValid(), "Failed to load point light shader!");
  OGL_ASSERT(pointLightShadowShader->isValid(),
             "Failed to load point light shadow shader!");
  OGL_ASSERT(lightCombineShader->isValid(),
             "Failed to load light combine shader!");
  OGL_ASSERT(skyboxShader->isValid(), "Failed to load skybox shader!");
  OGL_ASSERT(downsampleShader->isValid(), "Failed to load downsample shader!");
  OGL_ASSERT(upsampleShader->isValid(), "Failed to load upsample shader!");
  OGL_ASSERT(bloomShader->isValid(), "Failed to load bloom shader!");
  OGL_ASSERT(fxaaShader->isValid(), "Failed to load FXAA shader!");

  loadComputeShader("glsl/cull.comp.glsl", cullComputeShader);
  loadComputeShader("glsl/lighting/pointLightCull.comp.glsl",
                    pointLightCullShader);
  loadComputeShader("glsl/skin.comp.glsl", skinComputeShader);

  defaultShader->label("Deferred");
  pointLightShader->label("Point Light");
  lightCombineShader->label("Light Combine");
  skyboxShader->label("Skybox");
  downsampleShader->label("Downsample");
  upsampleShader->label("Upsample");

  bloomShader->label("Bloom");
  fxaaShader->label("FXAA");

  cullComputeShader.label("Cull Compute");
  pointLightCullShader.label("Point Light Cull Compute");
  skinComputeShader.label("Skin Compute");
}

Renderer::Renderer(Window& w, NCL::Scene& scene,
                   const RendererResourceInfo& info)
    : RendererBase(w, scene) {
  initState = false;
#ifdef _WIN32
  InitWithWin32(w);
#endif

  gl::initAttribs();

  // Make coords more DX like. (0, 0) is top left instead of bottom left, and
  // depth is 0 to 1, not -1 to 1
  glClipControl(GL_UPPER_LEFT, GL_ZERO_TO_ONE);

  windowSize = w.GetScreenSize();

  createShaders();

  buffers.vertices.init();
  buffers.indices.init();
  buffers.skinData.init();
  buffers.meshData.init();
  buffers.textures.init();
  buffers.materials.init();
  buffers.joints.init();
  buffers.indirectDraw.init();
  buffers.frameData.init();

  buffers.vertices.storage(sizeof(::NCL::Rendering::MeshData::Vertex) * 1'000);
  buffers.skinData.storage(sizeof(::NCL::Rendering::MeshData::Skin) * 1'000);
  buffers.indices.storage(sizeof(unsigned int) * 3'000);
  buffers.meshData.storage(sizeof(MeshData) * 10);
  buffers.textures.storage(sizeof(uint64_t) * 10);
  buffers.materials.storage(sizeof(MaterialData) * 10);
  buffers.joints.storage(sizeof(Matrix4) * 1'000);
  buffers.indirectDraw.storage(sizeof(gl::DrawElementsIndirectCommand) * 1'000);
  buffers.frameData.storage(
      sizeof(components::Camera::Uniforms) * 10 + sizeof(InstanceData) * 100 +
          sizeof(PointLightData) * 10,
      nullptr, gl::Buffer::Usage::WRITE | gl::Buffer::Usage::PERSISTENT);
  buffers.frameData.map(gl::Buffer::Mapping::WRITE |
                        gl::Buffer::Mapping::PERSISTENT |
                        gl::Buffer::Mapping::FLUSH_EXPLICIT);

  buffers.vertices.label("Vertex Buffer");
  buffers.skinData.label("Skin Data Buffer");
  buffers.indices.label("Index Buffer");
  buffers.meshData.label("Mesh Data Buffer");
  buffers.textures.label("Texture Buffer");
  buffers.materials.label("Material Buffer");
  buffers.indirectDraw.label("Indirect Draw Buffer");
  buffers.frameData.label("Frame Data Buffer");

  GLTFLoader::SetTextureConstructionFunction(
      [this](const std::string& str) { return LoadTexture(str); });

  blankVao.init();

  meshVao.init();
  meshVao.bindIndexBuffer(buffers.indices.id());
  meshVao.bindVertexBuffer(0, buffers.vertices.id(), 0,
                           sizeof(::NCL::Rendering::MeshData::Vertex));
  meshVao.bufferDivisor(1, 1);
  meshVao.attribFormat(0, 3, GL_FLOAT, GL_FALSE,
                       offsetof(::NCL::Rendering::MeshData::Vertex, position),
                       0);
  meshVao.attribFormat(1, 1, GL_FLOAT, GL_FALSE,
                       offsetof(::NCL::Rendering::MeshData::Vertex, u), 0);
  meshVao.attribFormat(2, 4, GL_FLOAT, GL_FALSE,
                       offsetof(::NCL::Rendering::MeshData::Vertex, colour), 0);
  meshVao.attribFormat(3, 3, GL_FLOAT, GL_FALSE,
                       offsetof(::NCL::Rendering::MeshData::Vertex, normal), 0);
  meshVao.attribFormat(4, 1, GL_FLOAT, GL_FALSE,
                       offsetof(::NCL::Rendering::MeshData::Vertex, v), 0);
  meshVao.attribFormat(5, 4, GL_FLOAT, GL_FALSE,
                       offsetof(::NCL::Rendering::MeshData::Vertex, tangent),
                       0);
  meshVao.attribFormat(6, 4, GL_FLOAT, GL_FALSE, offsetof(InstanceData, color),
                       1);
  meshVao.attribFormat(7, 4, GL_UNSIGNED_INT, GL_FALSE,
                       offsetof(InstanceData, materialIndex), 1);
  meshVao.attribFormat(8, 4, GL_FLOAT, GL_FALSE,
                       offsetof(InstanceData, modelMatrix), 1);
  meshVao.attribFormat(9, 4, GL_FLOAT, GL_FALSE,
                       offsetof(InstanceData, modelMatrix) + sizeof(Vector4),
                       1);
  meshVao.attribFormat(
      10, 4, GL_FLOAT, GL_FALSE,
      offsetof(InstanceData, modelMatrix) + sizeof(Vector4) * 2, 1);
  meshVao.attribFormat(
      11, 4, GL_FLOAT, GL_FALSE,
      offsetof(InstanceData, modelMatrix) + sizeof(Vector4) * 3, 1);

  recreateFrameBuffers();

  LoadMaterialLayers({GLTFMaterialLayer{}});

  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGuiIO& io = ImGui::GetIO();
  io.ConfigFlags |=
      ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_DockingEnable;
  ImGui::StyleColorsDark();

#ifdef _WIN32
  Win32Code::Win32Window* win32Window = (Win32Code::Win32Window*)&w;
  ImGui_ImplWin32_Init(win32Window->GetHandle());
#endif
  ImGui_ImplOpenGL3_Init("#version 460");

#ifndef NDEBUG
  debugLines.init();
  debugLines.storage(sizeof(DebugLine) * 1000, nullptr,
                     gl::Buffer::Usage::WRITE | gl::Buffer::Usage::PERSISTENT |
                         gl::Buffer::Usage::COHERENT);
  debugLines.label("Debug Lines Buffer");
  debugLines.map(gl::Buffer::Mapping::WRITE | gl::Buffer::Mapping::PERSISTENT |
                 gl::Buffer::Mapping::COHERENT);
  debugLineVao.init();
  debugLineVao.bindVertexBuffer(0, debugLines.id(), 0, sizeof(DebugLine));
  debugLineVao.attribFormat(0, 4, GL_FLOAT, GL_FALSE,
                            offsetof(DebugLine, color), 0);
  debugLineVao.attribFormat(1, 3, GL_FLOAT, GL_FALSE,
                            offsetof(DebugLine, position), 0);

  debugLineShader = std::static_pointer_cast<OGLShader>(
      LoadShader("debug/line.vert.glsl", "debug/line.frag.glsl"));
  OGL_ASSERT(debugLineShader->isValid(), "Failed to load debug line shader!");
#endif
}

Renderer::~Renderer() {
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

  recreateFrameBuffers();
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
