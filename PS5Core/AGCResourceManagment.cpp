#include "AGCRenderer.h"

#include "Mesh.h"
#include "MshLoader.h"
#include "ncl-logger.hpp"
#include <agc_texture_tool.h>
#include <filesystem>
#include <ps5-logger.hpp>
#include <vector>
#include <video_out.h>

namespace {
  uint8_t* allocDmem(sce::Agc::SizeAlign sizeAlign) {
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

    void* ptr = NULL;
    char namedStr[32];
    snprintf_s(namedStr, sizeof(namedStr), "agc_mesh_shader %d_%zuKB",
               allocCount++, size >> 10);
    ret = sceKernelMapNamedDirectMemory(
        &ptr, size, SCE_KERNEL_PROT_GPU_RW | SCE_KERNEL_PROT_CPU_RW, 0,
        offsetOut, alignment, namedStr);
    SCE_AGC_ASSERT_MSG(ret == SCE_OK, "Unable to map memory");
    return (uint8_t*)ptr;
  }
} // namespace

namespace NCL {
  namespace PS5 {
    void
    AGCRenderer::GBuffer::bind(sce::Agc::Core::BasicContext& context) const {
      auto& s = context.m_sb;
      s.setState(albedo.target);
      s.setState(normal.target);
      s.setState(emissiveAo.target);
      s.setState(material.target);
      s.setState(depth.target);
      s.setState(mask);
    }

    void AGCRenderer::LightBuffer::bind(
        sce::Agc::Core::BasicContext& context) const {
      auto& s = context.m_sb;
      s.setState(diffuse.target);
      s.setState(specular.target);
      s.setState(mask);
    }

    void AGCRenderer::MaskedTarget::bind(
        sce::Agc::Core::BasicContext& context) const {
      auto& s = context.m_sb;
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
      PS5_ASSERT(
          err == SCE_OK,
          "Failed to translate texture for depth render target, error: 0x",
          std::hex, err);
    }

    void AGCRenderer::DepthTexTarget::uncompress(
        sce::Agc::Core::BasicContext& context) {
      auto tk0 = sce::Agc::Toolkit::decompressDepthSurface(
          &context.m_dcb, &context.m_sb, &target);
      context.resetToolkitChangesAndSyncToGl2(tk0);
    }

    components::Animation
    AGCRenderer::LoadAnimation(const Rendering::MeshData& meshData,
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

      size_t jointsSize = joints.size() * sizeof(Matrix4);
      size_t requiredJointBufferSize = jointsSize + buffers.jointDataEnd;
      if (buffers.jointData.GetAllocation().size < requiredJointBufferSize) {
        auto newAlloc = MemoryAllocator::Allocate(requiredJointBufferSize,
                                                  sce::Agc::Alignment::kBuffer);
        memcpy(newAlloc.ptr, buffers.jointData.GetAllocation().ptr,
               buffers.jointDataEnd);

        sce::Agc::Core::BufferSpec spec;
        spec.initAsRegularBuffer(newAlloc.ptr, sizeof(Matrix4),
                                 requiredJointBufferSize / sizeof(Matrix4));
        sce::Agc::Core::Buffer newBuffer;
        sce::Agc::Core::initialize(&newBuffer, &spec);
        buffers.jointData = AGCBuffer(std::move(newBuffer), newAlloc);
      }
      uint32_t jointOffset = buffers.jointDataEnd / sizeof(Matrix4);

      memcpy(static_cast<uint8_t*>(buffers.jointData.GetAllocation().ptr) +
                 buffers.jointDataEnd,
             joints.data(), jointsSize);

      components::Animation anim{
          .jointOffset = jointOffset,
          .jointCount = static_cast<uint32_t>(animation.GetJointCount()),
          .frameCount = static_cast<uint32_t>(animation.GetFrameCount()),
          .frameRate = animation.GetFrameRate(),
      };

      buffers.jointDataEnd += jointsSize;
      return anim;
    }

    Rendering::Material
    AGCRenderer::LoadMaterial(const NCL::Rendering::MeshMaterial& mat) {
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
      g.mask.init().setMask(0, 0xf).setMask(1, 0xf).setMask(2, 0xf).setMask(
          3, 0xf);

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
          .setFormat(
              {T::k16_16_16_16Float, sce::Agc::Core::Swizzle::kRGBA_R4S4})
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
      spec.init()
          .setWidth(width)
          .setHeight(height)
          .setFormat(format)
          .setTileMode(sce::Agc::CxRenderTarget::TileMode::kRenderTarget);
      MaskedTarget f{};
      f.target.target = CreateColourBufferTarget(spec);
      f.target.target.setSlot(0);
      f.mask.init().setMask(0, 0xf);
      return f;
    }

    std::vector<Rendering::Mesh>
    AGCRenderer::LoadMeshes(const std::vector<std::string>& names) {
      std::vector<::NCL::Rendering::MeshData> meshData{};

      for (const auto& name : names) {
#ifndef NDEBUG
        std::filesystem::path path = name;

        auto ext = path.extension().string();

        PS5_ASSERT(ext != ".gltf" && ext != ".glb",
                   "GLTF loading uses a different function, please use "
                   "Renderer::LoadGltf for GLTF files! Failed to load mesh %s",
                   name.c_str());

        PS5_ASSERT(ext == ".msh",
                   "Unknown file extension %s. Failed to load %s", ext.c_str(),
                   name.c_str());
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
    AGCRenderer::LoadMeshes(const std::vector<Rendering::MeshData>& meshData) {
      size_t meshVerticesSize = 0;
      size_t meshSkinSize = 0;
      size_t meshIndicesSize = 0;
      size_t meshDataSize = 0;

      for (const auto& mesh : meshData) {
        meshVerticesSize +=
            mesh.GetVertexData().size() * sizeof(Rendering::MeshData::Vertex);
        meshSkinSize +=
            mesh.GetVertexData().size() * sizeof(Rendering::MeshData::Skin);
        meshIndicesSize += mesh.GetIndexData().size() * sizeof(unsigned int);
        meshDataSize += mesh.GetSubMeshCount() * sizeof(MeshData);
      }

      if (meshVerticesSize == 0 || meshIndicesSize == 0) {
        NCL_ERROR("No valid meshes to load! Verts: {}, Indicies:{}",
                  meshVerticesSize / sizeof(Rendering::MeshData::Vertex),
                  meshIndicesSize / sizeof(uint32_t));
        return {};
      }

      size_t requiredVerticesSize = buffers.vertexEnd + meshVerticesSize;
      size_t requiredSkinSize = buffers.skinDataEnd + meshSkinSize;
      size_t requiredIndicesSize = buffers.indexEnd + meshIndicesSize;
      size_t requiredMeshDataSize = buffers.meshDataEnd + meshDataSize;

      auto realloc = [this](AGCBuffer& buf, size_t size, size_t stride,
                            size_t written) {
        auto newAlloc =
            MemoryAllocator::Allocate(size, sce::Agc::Alignment::kBuffer);
        sce::Agc::Core::BufferSpec spec;
        spec.initAsRegularBuffer(newAlloc.ptr, stride, newAlloc.size / stride);
        sce::Agc::Core::Buffer newBuffer;
        sce::Agc::Core::initialize(&newBuffer, &spec);

        memcpy(newAlloc.ptr, buf.GetAllocation().ptr, written);
        toDealloc[currentSwap].emplace_back(std::move(buf));
        buf = AGCBuffer(std::move(newBuffer), newAlloc);
      };

      if (buffers.vertices.GetAllocation().size < requiredVerticesSize) {
        realloc(buffers.vertices, requiredVerticesSize,
                sizeof(Rendering::MeshData::Vertex), buffers.vertexEnd);
      }

      if (buffers.skinData.GetAGCPointer() != nullptr &&
          buffers.skinData.GetAllocation().size < requiredSkinSize) {
        realloc(buffers.skinData, requiredSkinSize,
                sizeof(Rendering::MeshData::Skin), buffers.skinDataEnd);
      }

      if (buffers.indices.GetAllocation().size < requiredIndicesSize) {
        realloc(buffers.indices, requiredIndicesSize, sizeof(uint32_t),
                buffers.indexEnd);
      }

      if (buffers.meshData.GetAllocation().size < requiredMeshDataSize) {
        realloc(buffers.meshData, requiredMeshDataSize, sizeof(MeshData),
                buffers.meshDataEnd);
      }

      std::vector<Rendering::Mesh> meshes{};

      uint32_t firstVertex =
          buffers.vertexEnd / sizeof(Rendering::MeshData::Vertex);
      uint32_t firstSkin =
          buffers.skinDataEnd / sizeof(Rendering::MeshData::Skin);
      uint32_t firstIndex = buffers.indexEnd / sizeof(uint32_t);
      uint32_t firstMesh = buffers.meshDataEnd / sizeof(MeshData);

      NCL::Rendering::MeshData::Vertex* vertexMapping =
          reinterpret_cast<NCL::Rendering::MeshData::Vertex*>(
              static_cast<uint8_t*>(buffers.vertices.GetAllocation().ptr) +
              buffers.vertexEnd);
      NCL::Rendering::MeshData::Skin* skinMapping =
          reinterpret_cast<NCL::Rendering::MeshData::Skin*>(
              static_cast<uint8_t*>(buffers.skinData.GetAllocation().ptr) +
              buffers.skinDataEnd);
      uint32_t* indexMapping = reinterpret_cast<uint32_t*>(
          static_cast<uint8_t*>(buffers.indices.GetAllocation().ptr) +
          buffers.indexEnd);
      MeshData* meshDataMapping = reinterpret_cast<MeshData*>(
          static_cast<uint8_t*>(buffers.meshData.GetAllocation().ptr) +
          buffers.meshDataEnd);

      for (auto& mesh : meshData) {
        memcpy(vertexMapping, mesh.GetVertexData().data(),
               mesh.GetVertexData().size() *
                   sizeof(Rendering::MeshData::Vertex));

        auto& skinData = mesh.GetSkinData();
        if (!skinData.empty()) {
          memcpy(skinMapping, skinData.data(),
                 skinData.size() * sizeof(Rendering::MeshData::Skin));
        }

        memcpy(indexMapping, mesh.GetIndexData().data(),
               mesh.GetIndexData().size() * sizeof(uint32_t));

        vertexMapping += mesh.GetVertexData().size();
        skinMapping += mesh.GetSkinData().size();
        indexMapping += mesh.GetIndexData().size();

        auto submeshes = mesh.GetSubMeshes();

        meshes.emplace_back(
            Mesh{.firstVertex = firstVertex,
                 .firstIndex = firstIndex,
                 .vertexCount = static_cast<uint32_t>(mesh.GetVertexCount()),
                 .skinOffset = firstSkin,
                 .subMeshes = std::move(submeshes)});

        for (auto& submesh : submeshes) {
          submesh.index = firstMesh++;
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

        PS5_DEBUG("Written mesh with ", mesh.GetVertexData().size(),
                  " vertices, ", mesh.GetIndexData().size(),
                  " indices at offsets ", firstVertex, ", ", firstIndex);

        firstVertex += mesh.GetVertexData().size();
        firstIndex += mesh.GetIndexData().size();
        firstSkin += skinData.size();
      }

      buffers.vertexEnd += meshVerticesSize;
      buffers.indexEnd += meshIndicesSize;
      buffers.skinDataEnd += meshSkinSize;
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

    LoadedGLTFScene AGCRenderer::LoadGltf(const std::string& filename) {
      LoadedGLTFScene scene;

      GLTFScene rawScene;
      NCL_ASSERT(GLTFLoader::Load(filename, rawScene),
                 "Failed to load GLTF scene {}", filename);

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

      NCL_ASSERT(meshes.size() == rawScene.meshes.size(),
                 "Mesh count mismatch when loading GLTF scene {}", filename);

      for (const auto& rootNode : rawScene.rootNodes) {
        scene.nodes.emplace_back();
        processNode(rootNode, meshes, materials, scene.nodes.back());
      }

      return scene;
    }

    Rendering::SharedTexture AGCRenderer::LoadTexture(const std::string& name) {
      auto t = std::make_shared<AGCTexture>(name);

      size_t requiredTextureSize =
          buffers.texturesEnd + sizeof(sce::Agc::Core::Texture);
      if (buffers.textures.GetAllocation().size < requiredTextureSize) {
        auto newAlloc = MemoryAllocator::Allocate(requiredTextureSize,
                                                  sce::Agc::Alignment::kBuffer);
        sce::Agc::Core::BufferSpec spec;
        spec.initAsRegularBuffer(newAlloc.ptr, sizeof(sce::Agc::Core::Texture),
                                 newAlloc.size /
                                     sizeof(sce::Agc::Core::Texture));
        sce::Agc::Core::Buffer newBuffer;
        sce::Agc::Core::initialize(&newBuffer, &spec);
        memcpy(newAlloc.ptr, buffers.textures.GetAllocation().ptr,
               buffers.texturesEnd);
        toDealloc[currentSwap].emplace_back(std::move(buffers.textures));
        buffers.textures = AGCBuffer(std::move(newBuffer), newAlloc);
      }

      sce::Agc::Core::Texture* texMapping =
          reinterpret_cast<sce::Agc::Core::Texture*>(
              static_cast<uint8_t*>(buffers.textures.GetAllocation().ptr) +
              buffers.texturesEnd);
      *texMapping = *t->GetAGCPointer();

      t->SetIndex(buffers.texturesEnd / sizeof(sce::Agc::Core::Texture));

      buffers.texturesEnd += sizeof(sce::Agc::Core::Texture);

      return t;
    }

    Rendering::SharedTexture AGCRenderer::LoadCubemap(const std::string& right,
                                                      const std::string& left,
                                                      const std::string& up,
                                                      const std::string& down,
                                                      const std::string& front,
                                                      const std::string& back) {
      return nullptr;
    }

    std::vector<uint32_t> AGCRenderer::LoadMaterialLayers(
        const std::vector<GLTFMaterialLayer>& layers) {
      std::vector<uint32_t> indices;
      indices.reserve(layers.size());

      size_t newMaterialDataSize = layers.size() * sizeof(GLTFMaterialLayer);
      size_t requiredMaterialDataSize =
          buffers.materialDataEnd + newMaterialDataSize;

      if (buffers.materialData.GetAllocation().size <
          requiredMaterialDataSize) {
        auto newAlloc = MemoryAllocator::Allocate(requiredMaterialDataSize,
                                                  sce::Agc::Alignment::kBuffer);
        memcpy(newAlloc.ptr, buffers.materialData.GetAllocation().ptr,
               buffers.materialDataEnd);

        sce::Agc::Core::BufferSpec spec;
        spec.initAsRegularBuffer(newAlloc.ptr, sizeof(MaterialData),
                                 requiredMaterialDataSize /
                                     sizeof(MaterialData));
        sce::Agc::Core::Buffer newBuffer;
        sce::Agc::Core::initialize(&newBuffer, &spec);
        toDealloc[currentSwap].emplace_back(std::move(buffers.materialData));
        buffers.materialData = AGCBuffer(std::move(newBuffer), newAlloc);
      }

      uint32_t index = buffers.materialDataEnd / sizeof(MaterialData);

      MaterialData data{};
      MaterialData* dataMapping = reinterpret_cast<MaterialData*>(
          static_cast<uint8_t*>(buffers.materialData.GetAllocation().ptr) +
          buffers.materialDataEnd);
      for (const auto& layer : layers) {
        data.albedoColour = layer.albedoColour;
        data.emissionColour = layer.emissionColour;
        data.metallicFactor = layer.metallicFactor;
        data.roughnessFactor = layer.roughnessFactor;
        data.alphaCutoff = layer.alphaCutoff;
        data.albedo = layer.albedo ? layer.albedo->GetIndex() : ~0u;
        data.bump = layer.bump ? layer.bump->GetIndex() : ~0u;
        data.occlusion = layer.occlusion ? layer.occlusion->GetIndex() : ~0u;
        data.emission = layer.emission ? layer.emission->GetIndex() : ~0u;
        data.metallic = layer.metallic ? layer.metallic->GetIndex() : ~0u;
        memcpy(dataMapping, &data, sizeof(MaterialData));
        indices.emplace_back(index++);
        ++dataMapping;
      }

      buffers.materialDataEnd += newMaterialDataSize;

      return indices;
    }

    sce::Agc::CxDepthRenderTarget AGCRenderer::CreateDepthBufferTarget(
        sce::Agc::Core::DepthRenderTargetSpec& depthSpec) {
      sce::Agc::CxDepthRenderTarget target;

      SceError error = sce::Agc::Core::initialize(&target, &depthSpec);
      SCE_AGC_ASSERT_MSG(error == SCE_OK,
                         "Failed to initialize Depth RenderTarget.");

      target.setStencilWrite(
          sce::Agc::CxDepthRenderTarget::StencilWrite::kDisable);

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
          MemoryAllocator::Allocate(allocationSize.m_size,
                                    allocationSize.m_align)
              .ptr);

      depthSpec.m_compression =
          sce::Agc::Core::MetadataCompression::kHtileDepth;
      sce::Agc::SizeAlign htSize = sce::Agc::Core::getSize(
          &depthSpec, sce::Agc::Core::DepthRenderTargetComponent::kHtile);
      depthSpec.setHtileAddress(allocDmem(htSize));

      return CreateDepthBufferTarget(depthSpec);
    }

    sce::Agc::CxRenderTarget AGCRenderer::CreateColourBufferTarget(
        sce::Agc::Core::RenderTargetSpec& renderSpec) {
      sce::Agc::SizeAlign allocationSize = sce::Agc::Core::getSize(&renderSpec);

      renderSpec.setDataAddress(
          MemoryAllocator::Allocate(allocationSize.m_size,
                                    allocationSize.m_align)
              .ptr);

      sce::Agc::SizeAlign cmaskSizeAlign = sce::Agc::Core::getSize(
          &renderSpec, sce::Agc::Core::RenderTargetComponent::kCmask);
      sce::Agc::SizeAlign fmaskSizeAlign = sce::Agc::Core::getSize(
          &renderSpec, sce::Agc::Core::RenderTargetComponent::kFmask);
      sce::Agc::SizeAlign dccSizeAlign = sce::Agc::Core::getSize(
          &renderSpec, sce::Agc::Core::RenderTargetComponent::kDcc);

      if (cmaskSizeAlign.m_size > 0) {
        renderSpec.setCmaskAddress(
            MemoryAllocator::Allocate(cmaskSizeAlign.m_size,
                                      cmaskSizeAlign.m_align)
                .ptr);
      }
      if (fmaskSizeAlign.m_size > 0) {
        renderSpec.m_fmaskAddress =
            MemoryAllocator::Allocate(fmaskSizeAlign.m_size,
                                      fmaskSizeAlign.m_align)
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
      frameContexts[currentSwap].m_dcb.setFlip(
          videoHandle, currentSwap, SCE_VIDEO_OUT_FLIP_MODE_VSYNC, 0);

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

      sce::Agc::submitGraphics(
          sce::Agc::GraphicsQueue::kNormal,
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

      swapLabels = (sce::Agc::Label*)MemoryAllocator::Allocate(
                       sizeof(sce::Agc::Label) * SWAPCOUNT, sizeof(uint64_t))
                       .ptr;

      SceVideoOutBuffers outBuffers[SWAPCOUNT];
      for (int i = 0; i < SWAPCOUNT; ++i) {
        RenderTargetTemp& buffer = backBuffers[i];

        buffer.spec.init();
        buffer.spec.m_width = SCREENWIDTH;
        buffer.spec.m_height = SCREENHEIGHT;

        buffer.spec.m_format = {sce::Agc::Core::TypedFormat::k8_8_8_8UNorm,
                                sce::Agc::Core::Swizzle::kRGBA_R4S4};
        buffer.spec.m_tileMode =
            sce::Agc::CxRenderTarget::TileMode::kRenderTarget;

        buffer.renderTarget = CreateColourBufferTarget(buffer.spec);
        buffer.targetMask.init().setMask(0, 0xf);

        outBuffers[i] = {};
        outBuffers[i].data = buffer.renderTarget.getDataAddress();

        swapLabels[i].m_value = 1;

        frameContexts[i].m_dcb.init(
            MemoryAllocator::Allocate(DCB_SIZE,
                                      sce::Agc::Alignment::kCommandBuffer)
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

      PS5_ASSERT(ret == SCE_OK, "Failed to register video out buffers: %d",
                 ret);

      defaultSampler.init()
          .setXyFilterMode(
              sce::Agc::Core::Sampler::FilterMode::kBilinear, // magnification
              sce::Agc::Core::Sampler::FilterMode::
                  kAnisoBilinear // minificaction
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
