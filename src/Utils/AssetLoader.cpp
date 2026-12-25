// standard headers
#include <fstream>
#include <filesystem>
#include <limits>
#include <memory>
#include <print>
#include <span>
#include <system_error>
#include <vector>

// external headers
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/quaternion.hpp>
#include <ktx.h>
#include <fastgltf/core.hpp>
#include <fastgltf/types.hpp>
#include <fastgltf/tools.hpp>
#include <fastgltf/util.hpp>
#include <fastgltf/glm_element_traits.hpp>
#include <meshoptimizer.h>

// project headers
#include "Lettuce/helper.hpp"
#include "Lettuce/Utils/AssetLoader.hpp"
#include "Lettuce/Core/HelperStructs.hpp"

using namespace Lettuce::Utils;
using namespace Lettuce::Rendering;

auto AssetLoader::LoadKtx2Texture(Device* pDevice, CommandAllocator commandAllocator, std::string_view path, uint32_t levelCount, bool highQuality) -> TextureView
{
    // Lettuce Target is Desktop Platform & Modern Devices
    // So, needs to support
    // compressed:
    // Normal     HDR     
    // BC5        BC6H/BC7
    // byte-aligned RAW
    // non byte-aligned RAW

    if (!std::filesystem::exists(path))
    {
        DebugPrint("[ASSET LOADER]", "File not found: {}", path);
        return {};
    }

    ktxTexture2* kTexture;
    auto pathStr = std::string(path);
    auto res = ktxTexture2_CreateFromNamedFile(pathStr.c_str(), KTX_TEXTURE_CREATE_LOAD_IMAGE_DATA_BIT, &kTexture);

    // TODO: handle res
    switch (res)
    {
    case ktx_error_code_e::KTX_SUCCESS: break;
    default:
        DebugPrint("[ASSET LOADER]", "Load Error: {}", path);
        return {};
    }

    if (ktxTexture2_NeedsTranscoding(kTexture))
    {
        DebugPrint("[ASSET LOADER]", "image transcoding initializated");
        ktxTexture2_Destroy(kTexture);
        auto res = ktxTexture2_CreateFromNamedFile(pathStr.c_str(), KTX_TEXTURE_CREATE_NO_FLAGS, &kTexture);

        ktx_transcode_fmt_e tf = highQuality ? KTX_TTF_BC7_RGBA : KTX_TTF_BC1_OR_3;
        auto resTranscoding = ktxTexture2_TranscodeBasis(kTexture, tf, 0);
    }

    // get params & data
    uint32_t texWidth = kTexture->baseWidth;
    uint32_t texHeight = kTexture->baseHeight;
    uint32_t texMipLevels = kTexture->numLevels;

    uint64_t imageSize = kTexture->dataSize;
    uint8_t* texData = kTexture->pData;

    // staging buffer in gpu
    MemoryViewDesc stagingInfo = {
        .size = imageSize,
        .cpuVisible = true,
    };
    auto stagingBuff = pDevice->CreateMemoryView(stagingInfo);
    auto stagingBuffInfo = pDevice->GetMemoryViewInfo(stagingBuff);
    memcpy(stagingBuffInfo.cpuAddress, texData, imageSize);

    DebugPrint("[ASSET LOADER]", "image size: {} KB", imageSize / (1024));
    DebugPrint("[ASSET LOADER]", "image format: {}", kTexture->vkFormat);
    DebugPrint("[ASSET LOADER]", "KTX: layers={}, faces={}, levels={}, cubemap={}",
        kTexture->numLayers, kTexture->numFaces,
        kTexture->numLevels, kTexture->isCubemap);

    // may cause UB if it's not correct
    Format format = Core::FromVkFormat((VkFormat)(kTexture->vkFormat));

    // create long resource
    const uint32_t layerCount = kTexture->numLayers;
    const uint32_t faceCount = kTexture->numFaces;
    const uint32_t totalLayers = layerCount * faceCount;
    TextureViewDesc texDesc = {
        texWidth, texHeight, kTexture->baseDepth, format, texMipLevels, totalLayers, kTexture->isCubemap,
    };
    auto tex = pDevice->CreateTextureView(texDesc);

    auto cmd = pDevice->AllocateCommandBuffer(commandAllocator);

    // create copies for the first mipmap, next blit levels
    for (uint32_t level = 0; level < kTexture->numLevels; ++level)
    {
        for (uint32_t layer = 0; layer < kTexture->numLayers; ++layer)
        {
            for (uint32_t face = 0; face < kTexture->numFaces; ++face)
            {
                ktx_size_t imageOffset = 0;

                const auto result = ktxTexture2_GetImageOffset(kTexture, level, layer, face, &imageOffset);

                if (result != KTX_SUCCESS)
                    continue;

                MemoryToTextureCopy copy = {
                    .srcMemory = stagingBuff,
                    .dstTexture = tex,
                    .srcOffset = static_cast<uint32_t>(imageOffset),
                    .mipmapLevel = level,
                    .layerBaseLevel = layer * kTexture->numFaces + face,
                    .layerCount = 1,
                };

                cmd.MemoryCopy(copy);
            }
        }
    }

    std::array<std::span<CommandBuffer>, 1> cmdArr = { std::span(&cmd, 1) };
    CommandBufferSubmitDesc cmdDesc = {
        .queueType = QueueType::Copy,
        .commandBuffers = std::span(cmdArr),
    };
    auto token = pDevice->SubmitAsync(cmdDesc);
    pDevice->WaitFor(token);

    pDevice->Destroy(stagingBuff);
    ktxTexture2_Destroy(kTexture);

    DebugPrint("[ASSET LOADER]", "texture: {} loaded successfully", path);

    return tex;
}

auto AssetLoader::LoadGtlfAsGeometry(Device* pDevice, std::string_view pathStr) -> GeometrySource
{
    /* LOAD GEOMETRY */
    auto path = std::filesystem::path(pathStr);
    if (!std::filesystem::exists(path)) [[unlikely]]
    {
        throw std::filesystem::filesystem_error("file does not exist", path, std::make_error_code(std::errc::no_such_file_or_directory));
    }

    auto parser = fastgltf::Parser();
    auto gltfData = fastgltf::GltfDataBuffer::FromPath(path);
    auto options = fastgltf::Options::LoadExternalBuffers;// | fastgltf::Options::LoadExternalImages;
    auto asset = parser.loadGltf(gltfData.get(), path.parent_path(), options);

    if (asset.error() != fastgltf::Error::None)
    {
        std::println("fastgltf Error: {}", fastgltf::getErrorName(asset.error()));
        throw LettuceException(LettuceResult::NotReady);
    }

    std::vector<float3> tempPosStream;
    std::vector<float3> tempNorStream;
    std::vector<float4> tempTanStream;
    std::vector<float2> tempUvsStream;
    std::vector<uint32_t> tempIdxStream;
    std::vector<meshopt_Meshlet> meshlets;
    std::vector<uint32_t> meshletVerts;
    std::vector<uint8_t> meshletTris;

    GeometrySource source;

    constexpr uint32_t maxVertices = 64;
    constexpr uint32_t minTriangles = 32;
    constexpr uint32_t maxTriangles = 126;
    constexpr float coneWeight = 0.5f;

    for (auto& mesh : asset->meshes)
    {
        const auto clustersOldSize = source.clusters.size();

        uint32_t localClusterIdx = 0;
        for (auto& prim : mesh.primitives)
        {
            // get attributes and accesors
            auto posIt = prim.findAttribute("POSITION");
            auto norIt = prim.findAttribute("NORMAL");
            auto tanIt = prim.findAttribute("TANGENT");
            auto uvsIt = prim.findAttribute("TEXCOORD_0");

            auto& posAcc = asset->accessors[posIt->accessorIndex];
            auto* norAcc = (norIt != prim.attributes.end()) ? &asset->accessors[norIt->accessorIndex] : nullptr;
            auto* tanAcc = (tanIt != prim.attributes.end()) ? &asset->accessors[tanIt->accessorIndex] : nullptr;;
            auto* uvsAcc = (uvsIt != prim.attributes.end()) ? &asset->accessors[uvsIt->accessorIndex] : nullptr;;
            auto& idxAcc = asset->accessors[prim.indicesAccessor.value()];

            const auto posCount = posAcc.count;
            const auto norCount = norAcc ? norAcc->count : 0;
            const auto tanCount = tanAcc ? tanAcc->count : 0;
            const auto uvsCount = uvsAcc ? uvsAcc->count : 0;
            const auto idxCount = idxAcc.count;

            // get sizes, resize vectors at sources and do copies
            tempPosStream.resize(posCount);
            tempNorStream.resize(norCount);
            tempTanStream.resize(tanCount);
            tempUvsStream.resize(uvsCount);
            tempIdxStream.resize(idxCount);

            fastgltf::copyFromAccessor<float3>(asset.get(), posAcc, tempPosStream.data());
            if (norCount > 0) fastgltf::copyFromAccessor<float3>(asset.get(), *norAcc, tempNorStream.data());
            if (tanCount > 0) fastgltf::copyFromAccessor<float4>(asset.get(), *tanAcc, tempTanStream.data());
            if (uvsCount > 0) fastgltf::copyFromAccessor<float2>(asset.get(), *uvsAcc, tempUvsStream.data());
            fastgltf::copyFromAccessor<uint32_t>(asset.get(), idxAcc, tempIdxStream.data());

            auto maxMeshlets = meshopt_buildMeshletsBound(idxAcc.count, maxVertices, maxTriangles);

            meshlets.resize(maxMeshlets);
            meshletVerts.resize(idxAcc.count);
            meshletTris.resize(idxAcc.count);

            auto meshletCount = meshopt_buildMeshletsSpatial(
                meshlets.data(),
                meshletVerts.data(),
                meshletTris.data(),
                tempIdxStream.data(),
                idxAcc.count,
                &tempPosStream.data()->x,
                posAcc.count,
                sizeof(float3),
                maxVertices,
                minTriangles,
                maxTriangles,
                coneWeight);
            meshlets.resize(meshletCount);

            source.positions.reserve(source.positions.size() + meshletVerts.size());
            if (norCount > 0) source.normals.reserve(source.normals.size() + meshletVerts.size());
            if (tanCount > 0) source.tangents.reserve(source.tangents.size() + meshletVerts.size());
            if (uvsCount > 0) source.texCoords0.reserve(source.texCoords0.size() + meshletVerts.size());

            source.indices.reserve(source.indices.size() + meshletTris.size());

            // copy vertices for each available stream
            for (const auto& ml : meshlets)
            {
                auto posOldSize = source.positions.size();
                auto norOldSize = source.normals.size();
                auto tanOldSize = source.tangents.size();
                auto uvsOldSize = source.texCoords0.size();
                auto idxOldSize = source.indices.size();

                // iter the range meshlet verts indices[vertex offset, vertex offset + vertex count]
                for (int i = ml.vertex_offset; i < ml.vertex_offset + ml.vertex_count; ++i)
                {
                    auto vertIdx = meshletVerts[i];
                    source.positions.push_back(tempPosStream[vertIdx]);

                    if (norCount > 0) source.normals.push_back(tempNorStream[vertIdx]);
                    if (tanCount > 0) source.tangents.push_back(tempTanStream[vertIdx]);
                    if (uvsCount > 0) source.texCoords0.push_back(tempUvsStream[vertIdx]);
                }

                // similar the previous one, but using meshlets triangles[]
                for (int idx = ml.triangle_offset; idx < ml.triangle_offset + (ml.triangle_count * 3); ++idx)
                    source.indices.push_back(meshletTris[idx]);

                // compute cone & centroid
                auto bounds = meshopt_computeMeshletBounds(
                    meshletVerts.data() + ml.vertex_offset,
                    meshletTris.data() + ml.triangle_offset,
                    ml.triangle_count,
                    &tempPosStream.data()->x,
                    posAcc.count,
                    sizeof(float3)
                );

                float4 cone = { bounds.cone_axis[0], bounds.cone_axis[1], bounds.cone_axis[2], bounds.cone_cutoff };
                float4 centroid = { bounds.center[0], bounds.center[1], bounds.center[2], bounds.radius };

                // computes AABB
                float3 aabbMin = tempPosStream[meshletVerts[ml.vertex_offset]];
                float3 aabbMax = aabbMin;

                for (int i = ml.vertex_offset; i < ml.vertex_offset + ml.vertex_count; ++i)
                {
                    auto pos = tempPosStream[meshletVerts[i]];
                    aabbMin = glm::min(aabbMin, pos);
                    aabbMax = glm::max(aabbMax, pos);
                }

                auto cluster = ClusterStorage{
                    .cone = cone,
                    .aabbMin = float4(aabbMin, 0),
                    .aabbMax = float4(aabbMax, 0),
                    .centroid = centroid,
                    .materialHeap = 0,
                    .materialID = 0,
                    .positionsBaseOffset = (uint32_t)(posOldSize),
                    .positionsCount = (uint32_t)(source.positions.size() - posOldSize),
                    .normalsBaseOffset = (uint32_t)(norOldSize),
                    .normalsCount = (uint32_t)(source.normals.size() - norOldSize),
                    .tangentsBaseOffset = (uint32_t)(tanOldSize),
                    .tangentsCount = (uint32_t)(source.tangents.size() - tanOldSize),
                    .texCoords0BaseOffset = (uint32_t)(uvsOldSize),
                    .texCoords0Count = (uint32_t)(source.texCoords0.size() - uvsOldSize),
                    .trianglesBaseOffset = (uint32_t)(idxOldSize),
                    .triangleCount = (uint32_t)(source.indices.size() - idxOldSize),
                    .clusterID = localClusterIdx,
                };
                source.clusters.push_back(cluster);
                ++localClusterIdx;
            }
            // DebugPrint("[ASSET LOADER REPORT]", "mesh {} meshlets {} vertices {} indices {}", mesh.name, meshlets.size(), posAcc.count, idxAcc.count);
        }

        auto meshData = MeshStorage{
            .aabbMin = {},
            .aabbMax = {},
            .clusterOffset = (uint32_t)(clustersOldSize),
            .clusterCount = (uint32_t)(source.clusters.size() - clustersOldSize),
        };
        source.meshes.push_back(meshData);

        // DebugPrint("                     ", "clusterOffset={} clusterCount={}\n", meshData.clusterOffset, meshData.clusterCount);
    }

    const auto& scene = asset->scenes.at(asset->defaultScene.value());
    source.instances.reserve(asset->nodes.size());

    struct NodeStackEntry
    {
        uint32_t nodeIdx;
        glm::mat4 parentTransform;
    };

    std::vector<NodeStackEntry> stack;
    stack.reserve(asset->nodes.size());

    for (auto it = scene.nodeIndices.rbegin(); it != scene.nodeIndices.rend(); ++it)
        stack.push_back({ static_cast<uint32_t>(*it), glm::identity<glm::mat4>() });


    while (!stack.empty())
    {
        const auto entry = stack.back();
        stack.pop_back();

        const auto& node = asset->nodes[entry.nodeIdx];
        auto localTransform = glm::identity<glm::mat4>();

        if (const auto* matrix = std::get_if<fastgltf::math::fmat4x4>(&node.transform))
        {
            localTransform = glm::make_mat4(matrix->data());
        }
        else if (const auto* trs = std::get_if<fastgltf::TRS>(&node.transform))
        {
            auto scaleMatrix = glm::scale(glm::mat4(1.0f), glm::vec3(trs->scale.x(), trs->scale.y(), trs->scale.z()));
            auto rotMatrix = glm::mat4_cast(glm::quat(trs->rotation.w(), trs->rotation.x(), trs->rotation.y(), trs->rotation.z()));
            auto translationMatrix = glm::translate(glm::mat4(1.0f), glm::vec3(trs->translation.x(), trs->translation.y(), trs->translation.z()));
            localTransform = translationMatrix * rotMatrix * scaleMatrix;
        }

        const auto worldTransform = entry.parentTransform * localTransform;

        if (node.meshIndex.has_value())
        {
            InstanceStorage instance = {
                .localTransform = worldTransform,
                .invLocalTransform = glm::inverse(worldTransform),
                .meshIdx = static_cast<uint32_t>(*node.meshIndex),
            };
            source.instances.push_back(instance);
        }

        // Reverse iteration preserves the original child ordering in DFS
        for (auto it = node.children.rbegin(); it != node.children.rend(); ++it)
        {
            NodeStackEntry frame = {
                .nodeIdx = static_cast<uint32_t>(*it),
                .parentTransform = worldTransform
            };
            stack.push_back(frame);
        }
    }
    DebugPrint("[ASSET LOADER STATISTICS]", "#(position, normal, tangent, uvs): {}, {}, {}, {}  \n #idx : {} \n #clusters : {} \n #meshes : {} \n", source.positions.size(), source.normals.size(), source.tangents.size(), source.texCoords0.size(), source.indices.size(), source.clusters.size(), source.meshes.size());

    return source;
}