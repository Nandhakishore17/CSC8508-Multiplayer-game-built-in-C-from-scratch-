#include "AGCRenderer.h"

#include "Mesh.h"
#include "MshLoader.h"
#include "ncl-logger.hpp"
#include <filesystem>
#include <ps5-logger.hpp>
#include <vector>
#include <video_out.h>

namespace {
uint8_t *allocDmem(sce::Agc::SizeAlign sizeAlign) {
  if (!sizeAlign.m_size) {
    return nullptr;
  }

  static uint32_t allocCount = 0;
  off_t offsetOut;

  const size_t alignment = (sizeAlign.m_align + 0xffffu) & ~0xffffu;
  const uint64_t size = (sizeAlign.m_size + 0xffffu) & ~0xffffu;

  int32_t ret = sceKernelAllocateMainDirectMemory(
      size, alignment, SCE_KERNEL_MTYPE_C_SHARED, &offsetOut);
  if (ret) {
    printf("sceKernelAllocateMainDirectMemory error:0x%x size:0x%zx\n", ret,
           size);
    return nullptr;
  }

  void *ptr = NULL;
  char namedStr[32];
  snprintf_s(namedStr, sizeof(namedStr), "agc_mesh_shader %d_%zuKB",
             allocCount++, size >> 10);
  ret = sceKernelMapNamedDirectMemory(
      &ptr, size, SCE_KERNEL_PROT_GPU_RW | SCE_KERNEL_PROT_CPU_RW, 0, offsetOut,
      alignment, namedStr);
  SCE_AGC_ASSERT_MSG(ret == SCE_OK, "Unable to map memory");
  return (uint8_t *)ptr;
}
} // namespace

namespace NCL {
namespace PS5 {
void AGCRenderer::GBuffer::bind(sce::Agc::Core::BasicContext &context) const {
  auto &s = context.m_sb;
  s.setState(albedo.target);
  s.setState(normal.target);
  s.setState(emissiveAo.target);
  s.setState(material.target);
  s.setState(depth.target);
  s.setState(mask);
}

void AGCRenderer::LightBuffer::bind(
    sce::Agc::Core::BasicContext &context) const {
  auto &s = context.m_sb;
  s.setState(diffuse.target);
  s.setState(specular.target);
  s.setState(mask);
}

void AGCRenderer::MaskedTarget::bind(
    sce::Agc::Core::BasicContext &context) const {
  auto &s = context.m_sb;
  s.setState(target.target);
  s.setState(mask);
}

void AGCRenderer::TexTarget::initTex() {
  SceError err = sce::Agc::Core::translate(
      &texture, &target, sce::Agc::Core::RenderTargetComponent::kData);
  PS5_ASSERT(err == SCE_OK,
             "Failed to translate texture for render target, error: 0x",
             std::hex, err);
}

void AGCRenderer::DepthTexTarget::initTex() {
  SceError err = sce::Agc::Core::translate(
      &texture, &target, sce::Agc::Core::DepthRenderTargetComponent::kDepth,
      sce::Agc::Core::MaintainCompression::kDisable);
  PS5_ASSERT(err == SCE_OK,
             "Failed to translate texture for depth render target, error: 0x",
             std::hex, err);
}

void AGCRenderer::DepthTexTarget::uncompress(
    sce::Agc::Core::BasicContext &context) {
  auto tk0 = sce::Agc::Toolkit::decompressDepthSurface(&context.m_dcb,
                                                       &context.m_sb, &target);
  context.resetToolkitChangesAndSyncToGl2(tk0);
}

void AGCRenderer::recreateGBuffer() {
  using T = sce::Agc::Core::TypedFormat;
  sce::Agc::Core::RenderTargetSpec spec;
  spec.init()
      .setWidth(SCREENWIDTH)
      .setHeight(SCREENHEIGHT)
      .setFormat({T::k8_8_8_8UNorm, sce::Agc::Core::Swizzle::kRGBA_R4S4})
      .setTileMode(sce::Agc::CxRenderTarget::TileMode::kRenderTarget);

  GBuffer g{};
  g.albedo.target = CreateColourBufferTarget(spec);
  spec.m_format.m_format = T::k16_16_16_16Float;
  g.normal.target = CreateColourBufferTarget(spec);
  spec.m_format.m_format = T::k8_8_8_8UNorm;
  g.emissiveAo.target = CreateColourBufferTarget(spec);
  g.material.target = CreateColourBufferTarget(spec);

  g.depth.target = CreateDepthBufferTarget(SCREENWIDTH, SCREENHEIGHT);

  g.albedo.target.setSlot(0);
  g.normal.target.setSlot(1);
  g.emissiveAo.target.setSlot(2);
  g.material.target.setSlot(3);
  g.mask.init().setMask(0, 0xf).setMask(1, 0xf).setMask(2, 0xf).setMask(3, 0xf);

  g.albedo.initTex();
  g.normal.initTex();
  g.emissiveAo.initTex();
  g.material.initTex();
  g.depth.initTex();

  gBuffer = std::move(g);
}

void AGCRenderer::recreateLightBuffer() {
  using T = sce::Agc::Core::TypedFormat;
  sce::Agc::Core::RenderTargetSpec spec;
  spec.init()
      .setWidth(SCREENWIDTH)
      .setHeight(SCREENHEIGHT)
      .setFormat({T::k16_16_16_16Float, sce::Agc::Core::Swizzle::kRGBA_R4S4})
      .setTileMode(sce::Agc::CxRenderTarget::TileMode::kRenderTarget);

  LightBuffer b{};

  b.diffuse.target = CreateColourBufferTarget(spec);
  b.specular.target = CreateColourBufferTarget(spec);

  b.diffuse.target.setSlot(0);
  b.specular.target.setSlot(1);

  b.mask.init().setMask(0, 0xf).setMask(1, 0xf);

  b.diffuse.initTex();
  b.specular.initTex();

  lightBuffer = std::move(b);
}

void AGCRenderer::recreateLightCombineBuffer() {
  using T = sce::Agc::Core::TypedFormat;

  lightCombineBuffer =
      createFbo({T::k16_16_16_16Float, sce::Agc::Core::Swizzle::kRGBA_R4S4},
                SCREENWIDTH, SCREENHEIGHT);

  lightCombineBuffer.target.initTex();
}

void AGCRenderer::recreatePostProcessBuffer() {}
void AGCRenderer::recreateBloomMips() {}

AGCRenderer::MaskedTarget
AGCRenderer::createFbo(sce::Agc::Core::DataFormat format, uint32_t width,
                       uint32_t height) {
  using T = sce::Agc::Core::TypedFormat;
  sce::Agc::Core::RenderTargetSpec spec;
  spec.init().setWidth(width).setHeight(height).setFormat(format).setTileMode(
      sce::Agc::CxRenderTarget::TileMode::kRenderTarget);
  MaskedTarget f{};
  f.target.target = CreateColourBufferTarget(spec);
  f.target.target.setSlot(0);
  f.mask.init().setMask(0, 0xf);
  return f;
}

std::vector<Rendering::Mesh>
AGCRenderer::LoadMeshes(const std::vector<std::string> &names) {
  std::vector<::NCL::Rendering::MeshData> meshData{};

  for (const auto &name : names) {
#ifndef NDEBUG
    std::filesystem::path path = name;

    auto ext = path.extension().string();

    PS5_ASSERT(ext != ".gltf" && ext != ".glb",
               "GLTF loading uses a different function, please use "
               "Renderer::LoadGltf for GLTF files! Failed to load mesh %s",
               name.c_str());

    PS5_ASSERT(ext == ".msh", "Unknown file extension %s. Failed to load %s",
               ext.c_str(), name.c_str());
#endif

    ::NCL::Rendering::MeshData m{};
    auto ret = MshLoader::LoadMesh(name, m);
    PS5_ASSERT(ret, "Failed to load mesh %s", name.c_str());

    meshData.emplace_back(std::move(m));
  }

  PS5_ASSERT(!meshData.empty(), "No valid meshes to load!");

  return LoadMeshes(meshData);
}

std::vector<Rendering::Mesh>
AGCRenderer::LoadMeshes(const std::vector<Rendering::MeshData> &meshData) {
  size_t meshVerticesSize = 0;
  size_t meshIndicesSize = 0;

  for (const auto &mesh : meshData) {
    meshVerticesSize += mesh.GetVertexData().size() *
                        sizeof(Rendering::MeshData::SkinnedVertex);
    meshIndicesSize += mesh.GetIndexData().size() * sizeof(unsigned int);
  }

  if (meshVerticesSize == 0 || meshIndicesSize == 0) {
    NCL_ERROR("No valid meshes to load! Verts: {}, Indicies:{}",
              meshVerticesSize / sizeof(Rendering::MeshData::SkinnedVertex),
              meshIndicesSize / sizeof(uint32_t));
    return {};
  }

  size_t requiredVerticesSize = buffers.vertexEnd + meshVerticesSize;
  size_t requiredIndicesSize = buffers.indexEnd + meshIndicesSize;

  if (buffers.vertices.GetAllocation().size < requiredVerticesSize) {
    auto newAlloc = MemoryAllocator::Allocate(
        std::max(requiredVerticesSize,
                 buffers.vertices.GetAllocation().size * 2),
        sce::Agc::Alignment::kBuffer);
    sce::Agc::Core::BufferSpec vertexBufSpec;
    vertexBufSpec.initAsRegularBuffer(
        newAlloc.ptr, sizeof(Rendering::MeshData::SkinnedVertex),
        newAlloc.size / sizeof(Rendering::MeshData::SkinnedVertex));
    sce::Agc::Core::Buffer newBuffer;
    {
      SceError error = sce::Agc::Core::initialize(&newBuffer, &vertexBufSpec);
      PS5_ASSERT(error == SCE_OK, "Failed to create vertex AGC Buffer.");
    }

    if (buffers.vertices.GetAllocation().valid()) {
      buffers.vertices.GetAllocation().copyTo(newAlloc.ptr, buffers.vertexEnd);
      toDealloc[currentSwap].emplace_back(std::move(buffers.vertices));
    }
    buffers.vertices = AGCBuffer(newBuffer, std::move(newAlloc));
  }

  if (buffers.indices.GetAllocation().size < requiredIndicesSize) {
    auto newAlloc = MemoryAllocator::Allocate(
        std::max(requiredIndicesSize, buffers.indices.GetAllocation().size * 2),
        sce::Agc::Alignment::kBuffer);
    sce::Agc::Core::BufferSpec indexBufSpec;
    indexBufSpec.initAsRegularBuffer(newAlloc.ptr, sizeof(uint32_t),
                                     newAlloc.size / sizeof(uint32_t));
    sce::Agc::Core::Buffer newBuffer;
    {
      SceError error = sce::Agc::Core::initialize(&newBuffer, &indexBufSpec);
      PS5_ASSERT(error == SCE_OK, "Failed to create index AGC Buffer.");
    }
    if (buffers.indices.GetAllocation().valid()) {
      buffers.indices.GetAllocation().copyTo(newAlloc.ptr, buffers.indexEnd);
      toDealloc[currentSwap].emplace_back(std::move(buffers.indices));
    }
    buffers.indices = AGCBuffer(newBuffer, std::move(newAlloc));
  }

  std::vector<Rendering::Mesh> meshes{};

  uint32_t firstVertex =
      buffers.vertexEnd / sizeof(Rendering::MeshData::SkinnedVertex);
  uint32_t firstIndex = buffers.indexEnd / sizeof(uint32_t);

  NCL::Rendering::MeshData::SkinnedVertex *vertexMapping =
      reinterpret_cast<NCL::Rendering::MeshData::SkinnedVertex *>(
          static_cast<uint8_t *>(buffers.vertices.GetAllocation().ptr) +
          buffers.vertexEnd);
  uint32_t *indexMapping = reinterpret_cast<uint32_t *>(
      static_cast<uint8_t *>(buffers.indices.GetAllocation().ptr) +
      buffers.indexEnd);
  for (auto &mesh : meshData) {
    memcpy(vertexMapping, mesh.GetVertexData().data(),
           mesh.GetVertexData().size() *
               sizeof(Rendering::MeshData::SkinnedVertex));

    memcpy(indexMapping, mesh.GetIndexData().data(),
           mesh.GetIndexData().size() * sizeof(unsigned int));

    vertexMapping += mesh.GetVertexData().size();
    indexMapping += mesh.GetIndexData().size();

    auto submeshes = mesh.GetSubMeshes();
    if (submeshes.empty()) {
      submeshes.push_back(
          {0, static_cast<int32_t>(mesh.GetIndexData().size())});
    }

    meshes.emplace_back(firstVertex, firstIndex, std::move(submeshes));
  }

  buffers.vertexEnd += meshVerticesSize;
  buffers.indexEnd += meshIndicesSize;

  return meshes;
}
namespace {
void processNode(const std::shared_ptr<GLTFNode> &node,
                 const std::vector<Mesh> &meshes,
                 const std::vector<Material> &materials,
                 LoadedGLTFNode &loadedNode) {
  if (node->mesh != ~0u) {
    loadedNode.mesh = meshes[node->mesh];

    loadedNode.material = materials[node->mesh];
  }

  loadedNode.localMatrix = node->localMatrix;

  for (const auto &child : node->children) {
    loadedNode.children.emplace_back();
    processNode(child, meshes, materials, loadedNode.children.back());
  }
}
} // namespace

LoadedGLTFScene AGCRenderer::LoadGltf(const std::string &filename) {
  LoadedGLTFScene scene;

  GLTFScene rawScene;
  NCL_ASSERT(GLTFLoader::Load(filename, rawScene),
             "Failed to load GLTF scene {}", filename);

  auto meshes = LoadMeshes(rawScene.meshes);
  auto materialLayers = LoadMaterialLayers(rawScene.materialLayers);

  std::vector<Material> materials;
  materials.reserve(rawScene.materials.size());
  for (const Material &material : rawScene.materials) {
    Material mat = material;
    for (uint32_t &index : mat.indices) {
      index = materialLayers[index];
    }
    materials.emplace_back(std::move(mat));
  }

  NCL_ASSERT(meshes.size() == rawScene.meshes.size(),
             "Mesh count mismatch when loading GLTF scene {}", filename);

  for (const auto &rootNode : rawScene.rootNodes) {
    scene.nodes.emplace_back();
    processNode(rootNode, meshes, materials, scene.nodes.back());
  }

  return scene;
}

Rendering::SharedTexture AGCRenderer::LoadTexture(const std::string &name) {
  return nullptr;
}
Rendering::SharedShader AGCRenderer::LoadShader(const std::string &vertex,
                                                const std::string &fragment) {
  return nullptr;
}

Rendering::SharedTexture
AGCRenderer::LoadCubemap(const std::string &right, const std::string &left,
                         const std::string &up, const std::string &down,
                         const std::string &front, const std::string &back) {
  return nullptr;
}

std::vector<size_t>
AGCRenderer::LoadMaterialLayers(const std::vector<GLTFMaterialLayer> &layers) {
  return std::vector{0, layers.size()};
}

sce::Agc::CxDepthRenderTarget AGCRenderer::CreateDepthBufferTarget(
    sce::Agc::Core::DepthRenderTargetSpec &depthSpec) {
  sce::Agc::CxDepthRenderTarget target;

  SceError error = sce::Agc::Core::initialize(&target, &depthSpec);
  SCE_AGC_ASSERT_MSG(error == SCE_OK,
                     "Failed to initialize Depth RenderTarget.");

  target.setStencilWrite(sce::Agc::CxDepthRenderTarget::StencilWrite::kDisable);

  target.setDepthClearValue(1.0f);

  return target;
}

sce::Agc::CxDepthRenderTarget
AGCRenderer::CreateDepthBufferTarget(uint32_t width, uint32_t height) {
  sce::Agc::Core::DepthRenderTargetSpec depthSpec;
  depthSpec.init();
  depthSpec.m_width = width;
  depthSpec.m_height = height;

  depthSpec.setDepthFormat(
      sce::Agc::CxDepthRenderTarget::DepthFormat::k32Float);
  depthSpec.setStencilFormat(
      sce::Agc::CxDepthRenderTarget::StencilFormat::kInvalid);

  sce::Agc::SizeAlign allocationSize = sce::Agc::Core::getSize(&depthSpec);

  depthSpec.setDepthAddress(
      MemoryAllocator::Allocate(allocationSize.m_size, allocationSize.m_align)
          .ptr);

  depthSpec.m_compression = sce::Agc::Core::MetadataCompression::kHtileDepth;
  sce::Agc::SizeAlign htSize = sce::Agc::Core::getSize(
      &depthSpec, sce::Agc::Core::DepthRenderTargetComponent::kHtile);
  depthSpec.setHtileAddress(allocDmem(htSize));

  return CreateDepthBufferTarget(depthSpec);
}

sce::Agc::CxRenderTarget AGCRenderer::CreateColourBufferTarget(
    sce::Agc::Core::RenderTargetSpec &renderSpec) {
  sce::Agc::SizeAlign allocationSize = sce::Agc::Core::getSize(&renderSpec);

  renderSpec.setDataAddress(
      MemoryAllocator::Allocate(allocationSize.m_size, allocationSize.m_align)
          .ptr);

  sce::Agc::SizeAlign cmaskSizeAlign = sce::Agc::Core::getSize(
      &renderSpec, sce::Agc::Core::RenderTargetComponent::kCmask);
  sce::Agc::SizeAlign fmaskSizeAlign = sce::Agc::Core::getSize(
      &renderSpec, sce::Agc::Core::RenderTargetComponent::kFmask);
  sce::Agc::SizeAlign dccSizeAlign = sce::Agc::Core::getSize(
      &renderSpec, sce::Agc::Core::RenderTargetComponent::kDcc);

  if (cmaskSizeAlign.m_size > 0) {
    renderSpec.setCmaskAddress(
        MemoryAllocator::Allocate(cmaskSizeAlign.m_size, cmaskSizeAlign.m_align)
            .ptr);
  }
  if (fmaskSizeAlign.m_size > 0) {
    renderSpec.m_fmaskAddress =
        MemoryAllocator::Allocate(fmaskSizeAlign.m_size, fmaskSizeAlign.m_align)
            .ptr;
  }
  if (dccSizeAlign.m_size > 0) {
    renderSpec.m_dccAddress =
        MemoryAllocator::Allocate(dccSizeAlign.m_size, dccSizeAlign.m_align)
            .ptr;
  }

  sce::Agc::CxRenderTarget target;

  SceError error = sce::Agc::Core::initialize(&target, &renderSpec);
  SCE_AGC_ASSERT_MSG(error == SCE_OK,
                     "Failed to initialize Colour RenderTarget.");

  return target;
}

sce::Agc::CxRenderTarget
AGCRenderer::CreateColourBufferTarget(uint32_t width, uint32_t height,
                                      sce::Agc::Core::DataFormat format) {
  sce::Agc::Core::RenderTargetSpec renderSpec;
  renderSpec.init();
  renderSpec.m_width = width;
  renderSpec.m_height = height;
  renderSpec.m_format = format;

  renderSpec.m_tileMode = sce::Agc::CxRenderTarget::TileMode::kRenderTarget;

  return CreateColourBufferTarget(renderSpec);
}

void AGCRenderer::SwapBuffers() {
  frameContexts[currentSwap].m_dcb.setFlip(videoHandle, currentSwap,
                                           SCE_VIDEO_OUT_FLIP_MODE_VSYNC, 0);

  sce::Agc::Core::gpuSyncEvent(
      &frameContexts[currentSwap].m_dcb,
      // The SyncWaitMode controls how the GPU's Command Processor (CP)
      // handles the synchronization. By setting this to kAsynchronous, we
      // tell the CP that it doesn't have to wait for this operation to
      // finish before it can start the next frame. Instead, we could ask it
      // to drain all graphics work first, but that would be more aggressive
      // than we need to be here.
      sce::Agc::Core::SyncWaitMode::kAsynchronous,
      // Request dirty cache lines in GL2 to be written to memory.
      sce::Agc::Core::SyncCacheOp::kGl2Writeback,
      // Write the flip label and make it visible to the CPU.
      sce::Agc::Core::SyncLabelVisibility::kCpu, &swapLabels[currentSwap],
      // We write the value "1" to the flip label.
      1);

  sce::Agc::submitGraphics(sce::Agc::GraphicsQueue::kNormal,
                           frameContexts[currentSwap].m_dcb.getSubmitPointer(),
                           frameContexts[currentSwap].m_dcb.getSubmitSize());

  sce::Agc::suspendPoint();

  currentSwap = (currentSwap + 1) % SWAPCOUNT;
}

void AGCRenderer::setupRenderCore() {
  SceError error = sce::Agc::init();
  PS5_ASSERT(error == SCE_OK, "Failed to initialize AGC!");

  videoHandle = sceVideoOutOpen(SCE_USER_SERVICE_USER_ID_SYSTEM,
                                SCE_VIDEO_OUT_BUS_TYPE_MAIN, 0, NULL);
  PS5_ASSERT(videoHandle >= 0, "sceVideoOutOpen() returns handle=%d\n",
             videoHandle);

  sce::Agc::ResourceRegistration::registerDefaultOwner(nullptr);

  swapLabels = (sce::Agc::Label *)MemoryAllocator::Allocate(
                   sizeof(sce::Agc::Label) * SWAPCOUNT, sizeof(uint64_t))
                   .ptr;

  SceVideoOutBuffers outBuffers[SWAPCOUNT];
  for (int i = 0; i < SWAPCOUNT; ++i) {
    RenderTargetTemp &buffer = backBuffers[i];

    buffer.spec.init();
    buffer.spec.m_width = SCREENWIDTH;
    buffer.spec.m_height = SCREENHEIGHT;

    buffer.spec.m_format = {sce::Agc::Core::TypedFormat::k8_8_8_8UNorm,
                            sce::Agc::Core::Swizzle::kRGBA_R4S4};
    buffer.spec.m_tileMode = sce::Agc::CxRenderTarget::TileMode::kRenderTarget;

    buffer.renderTarget = CreateColourBufferTarget(buffer.spec);
    buffer.targetMask.init().setMask(0, 0xf);

    outBuffers[i] = {};
    outBuffers[i].data = buffer.renderTarget.getDataAddress();

    swapLabels[i].m_value = 1;

    frameContexts[i].m_dcb.init(
        MemoryAllocator::Allocate(DCB_SIZE, sce::Agc::Alignment::kCommandBuffer)
            .ptr,
        DCB_SIZE,
        nullptr,  // This would be the out-of-memory callback.
        nullptr); // This would be the user defined payload for the
                  // out-of-memory callback.

    frameContexts[i].m_bdr.init(&frameContexts[i].m_dcb,
                                &frameContexts[i].m_dcb);
    frameContexts[i].m_sb.init(
        256, // This is the size of a chunk in the StateBuffer, defining the
             // largest size of a load packet's payload.
        &frameContexts[i].m_dcb, &frameContexts[i].m_dcb);
  }

  SceVideoOutBufferAttribute2 attribute;
  sce::Agc::Core::translate(&attribute, &backBuffers[0].spec,
                            sce::Agc::Core::Colorimetry::kSrgb,
                            sce::Agc::Core::Colorimetry::kBt709);
  int32_t ret = sceVideoOutRegisterBuffers2(
      videoHandle, videoOutputSet, 0, outBuffers, SWAPCOUNT, &attribute,
      SCE_VIDEO_OUT_BUFFER_ATTRIBUTE_CATEGORY_UNCOMPRESSED, nullptr);

  PS5_ASSERT(ret == SCE_OK, "Failed to register video out buffers: %d", ret);

  defaultSampler.init()
      .setXyFilterMode(
          sce::Agc::Core::Sampler::FilterMode::kBilinear,     // magnification
          sce::Agc::Core::Sampler::FilterMode::kAnisoBilinear // minificaction
          )
      .setMipFilterMode(sce::Agc::Core::Sampler::MipFilterMode::kLinear);

  pixelSampler.init()
      .setXyFilterMode(
          sce::Agc::Core::Sampler::FilterMode::kPoint, // magnification
          sce::Agc::Core::Sampler::FilterMode::kPoint  // minificaction
          )
      .setMipFilterMode(sce::Agc::Core::Sampler::MipFilterMode::kPoint);

  recreateFrameBuffers();

  PS5_DEBUG("AGC Core setup complete");
}

} // namespace PS5
} // namespace NCL
