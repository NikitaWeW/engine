#include "engine/renderer/ResourceManager.hpp"
#include "engine/renderer/SceneRenderer.hpp"
#include "engine/renderer/RenderUtils.hpp"

using namespace egn;

Entity egn::makePipeline(Registry &reg, VkDevice device, std::string_view shaderPath, vk::GraphicsPipelineCreateInfo const &ci,
    vk::PipelineLayoutCreateInfo layout, ShaderType shaderType) {
    if(shaderType == ShaderType::Auto) {
        auto ext = shaderPath.substr(shaderPath.find_last_of('.'));
        if(ext == ".glsl") {
            shaderType = ShaderType::Glsl;
        } else if(ext == ".slang") {
            shaderType = ShaderType::Slang;
        } else {
            LOG_ERROR("Could not deduce shader type for extension \"{}\" in \"{}\"", ext, shaderPath);
            return { };
        }
    }
    vk::ShaderCreateInfo shaderCI{
        .backend = shaderType == ShaderType::Glsl ? vk::ShaderBackend::GLSL : vk::ShaderBackend::SLANG,
        .src = "shaders/" + std::string(shaderPath),
        .bin = "shaders-bin/" + std::string(shaderPath),
        .device = device,
        .includeDirs = { "shaders" },
        .systemIncludeDirs = { "shaders/lib" },
        .definitions = { },
        .debugInfo = true,
    };

    auto e = reg.create();
    e.emplace<vk::Shader>(vk::makeShader(shaderCI));
    if(!e.get<vk::Shader>().valid) {
        LOG_ERROR("Failed to create shader!");
        e.destroy();
        return INVALID_ENTITY;
    }
    e.emplace<vk::Pipeline>(vk::makePipeline(e.get<vk::Shader>(), layout, ci));
    if(!e.get<vk::Pipeline>().valid) {
        LOG_ERROR("Failed to create pipeline!");
        vk::destroy(e.get<vk::Shader>());
        e.destroy();
        return INVALID_ENTITY;
    }
    vk::allocateDescriptors(e.get<vk::Pipeline>());
    e.name(shaderPath);
    return e;
}

constexpr VkFormat egn::toVkFormat(ImageFormat const &format) noexcept {
    using Type = ImageFormat::Type;
    using Swiz = ImageFormat::ComponentSwizzle;

    constexpr auto packKey = [](unsigned r, unsigned g, unsigned b, unsigned a, Type t) constexpr -> uint64_t {
        return (static_cast<uint64_t>(r & 0xFF) << 32) | (static_cast<uint64_t>(g & 0xFF) << 24) | (static_cast<uint64_t>(b & 0xFF) << 16) |
               (static_cast<uint64_t>(a & 0xFF) << 8) | static_cast<uint64_t>(t);
    };

    const bool isBgraSwizzle = format.swizzle.r == Swiz::B && (format.swizzle.g == Swiz::G || format.swizzle.g == Swiz::IDENTITY) &&
                               format.swizzle.b == Swiz::R && (format.swizzle.a == Swiz::A || format.swizzle.a == Swiz::IDENTITY);

    const uint64_t key = packKey(format.packing.r, format.packing.g, format.packing.b, format.packing.a, format.type);

    switch(key) {
        case packKey(8, 0, 0, 0, Type::UNORM): return VK_FORMAT_R8_UNORM;
        case packKey(8, 0, 0, 0, Type::SNORM): return VK_FORMAT_R8_SNORM;
        case packKey(8, 0, 0, 0, Type::UINT): return VK_FORMAT_R8_UINT;
        case packKey(8, 0, 0, 0, Type::SINT): return VK_FORMAT_R8_SINT;
        case packKey(8, 0, 0, 0, Type::SRGB): return VK_FORMAT_R8_SRGB;

        case packKey(8, 8, 0, 0, Type::UNORM): return VK_FORMAT_R8G8_UNORM;
        case packKey(8, 8, 0, 0, Type::SNORM): return VK_FORMAT_R8G8_SNORM;
        case packKey(8, 8, 0, 0, Type::UINT): return VK_FORMAT_R8G8_UINT;
        case packKey(8, 8, 0, 0, Type::SINT): return VK_FORMAT_R8G8_SINT;
        case packKey(8, 8, 0, 0, Type::SRGB): return VK_FORMAT_R8G8_SRGB;

        case packKey(8, 8, 8, 0, Type::UNORM): return isBgraSwizzle ? VK_FORMAT_B8G8R8_UNORM : VK_FORMAT_R8G8B8_UNORM;
        case packKey(8, 8, 8, 0, Type::SNORM): return isBgraSwizzle ? VK_FORMAT_B8G8R8_SNORM : VK_FORMAT_R8G8B8_SNORM;
        case packKey(8, 8, 8, 0, Type::UINT): return isBgraSwizzle ? VK_FORMAT_B8G8R8_UINT : VK_FORMAT_R8G8B8_UINT;
        case packKey(8, 8, 8, 0, Type::SINT): return isBgraSwizzle ? VK_FORMAT_B8G8R8_SINT : VK_FORMAT_R8G8B8_SINT;
        case packKey(8, 8, 8, 0, Type::SRGB): return isBgraSwizzle ? VK_FORMAT_B8G8R8_SRGB : VK_FORMAT_R8G8B8_SRGB;

        case packKey(8, 8, 8, 8, Type::UNORM): return isBgraSwizzle ? VK_FORMAT_B8G8R8A8_UNORM : VK_FORMAT_R8G8B8A8_UNORM;
        case packKey(8, 8, 8, 8, Type::SNORM): return isBgraSwizzle ? VK_FORMAT_B8G8R8A8_SNORM : VK_FORMAT_R8G8B8A8_SNORM;
        case packKey(8, 8, 8, 8, Type::UINT): return isBgraSwizzle ? VK_FORMAT_B8G8R8A8_UINT : VK_FORMAT_R8G8B8A8_UINT;
        case packKey(8, 8, 8, 8, Type::SINT): return isBgraSwizzle ? VK_FORMAT_B8G8R8A8_SINT : VK_FORMAT_R8G8B8A8_SINT;
        case packKey(8, 8, 8, 8, Type::SRGB): return isBgraSwizzle ? VK_FORMAT_B8G8R8A8_SRGB : VK_FORMAT_R8G8B8A8_SRGB;

        case packKey(16, 0, 0, 0, Type::UNORM): return VK_FORMAT_R16_UNORM;
        case packKey(16, 0, 0, 0, Type::SNORM): return VK_FORMAT_R16_SNORM;
        case packKey(16, 0, 0, 0, Type::UINT): return VK_FORMAT_R16_UINT;
        case packKey(16, 0, 0, 0, Type::SINT): return VK_FORMAT_R16_SINT;
        case packKey(16, 0, 0, 0, Type::SFLOAT): return VK_FORMAT_R16_SFLOAT;

        case packKey(16, 16, 0, 0, Type::UNORM): return VK_FORMAT_R16G16_UNORM;
        case packKey(16, 16, 0, 0, Type::SNORM): return VK_FORMAT_R16G16_SNORM;
        case packKey(16, 16, 0, 0, Type::UINT): return VK_FORMAT_R16G16_UINT;
        case packKey(16, 16, 0, 0, Type::SINT): return VK_FORMAT_R16G16_SINT;
        case packKey(16, 16, 0, 0, Type::SFLOAT): return VK_FORMAT_R16G16_SFLOAT;

        case packKey(16, 16, 16, 0, Type::UNORM): return VK_FORMAT_R16G16B16_UNORM;
        case packKey(16, 16, 16, 0, Type::SNORM): return VK_FORMAT_R16G16B16_SNORM;
        case packKey(16, 16, 16, 0, Type::UINT): return VK_FORMAT_R16G16B16_UINT;
        case packKey(16, 16, 16, 0, Type::SINT): return VK_FORMAT_R16G16B16_SINT;
        case packKey(16, 16, 16, 0, Type::SFLOAT): return VK_FORMAT_R16G16B16_SFLOAT;

        case packKey(16, 16, 16, 16, Type::UNORM): return VK_FORMAT_R16G16B16A16_UNORM;
        case packKey(16, 16, 16, 16, Type::SNORM): return VK_FORMAT_R16G16B16A16_SNORM;
        case packKey(16, 16, 16, 16, Type::UINT): return VK_FORMAT_R16G16B16A16_UINT;
        case packKey(16, 16, 16, 16, Type::SINT): return VK_FORMAT_R16G16B16A16_SINT;
        case packKey(16, 16, 16, 16, Type::SFLOAT): return VK_FORMAT_R16G16B16A16_SFLOAT;

        case packKey(32, 0, 0, 0, Type::UINT): return VK_FORMAT_R32_UINT;
        case packKey(32, 0, 0, 0, Type::SINT): return VK_FORMAT_R32_SINT;
        case packKey(32, 0, 0, 0, Type::SFLOAT): return VK_FORMAT_R32_SFLOAT;

        case packKey(32, 32, 0, 0, Type::UINT): return VK_FORMAT_R32G32_UINT;
        case packKey(32, 32, 0, 0, Type::SINT): return VK_FORMAT_R32G32_SINT;
        case packKey(32, 32, 0, 0, Type::SFLOAT): return VK_FORMAT_R32G32_SFLOAT;

        case packKey(32, 32, 32, 0, Type::UINT): return VK_FORMAT_R32G32B32_UINT;
        case packKey(32, 32, 32, 0, Type::SINT): return VK_FORMAT_R32G32B32_SINT;
        case packKey(32, 32, 32, 0, Type::SFLOAT): return VK_FORMAT_R32G32B32_SFLOAT;

        case packKey(32, 32, 32, 32, Type::UINT): return VK_FORMAT_R32G32B32A32_UINT;
        case packKey(32, 32, 32, 32, Type::SINT): return VK_FORMAT_R32G32B32A32_SINT;
        case packKey(32, 32, 32, 32, Type::SFLOAT): return VK_FORMAT_R32G32B32A32_SFLOAT;

        case packKey(5, 6, 5, 0, Type::UNORM): return isBgraSwizzle ? VK_FORMAT_B5G6R5_UNORM_PACK16 : VK_FORMAT_R5G6B5_UNORM_PACK16;
        case packKey(4, 4, 4, 4, Type::UNORM): return isBgraSwizzle ? VK_FORMAT_B4G4R4A4_UNORM_PACK16 : VK_FORMAT_R4G4B4A4_UNORM_PACK16;
        case packKey(10, 10, 10, 2, Type::UNORM): return isBgraSwizzle ? VK_FORMAT_A2B10G10R10_UNORM_PACK32 : VK_FORMAT_A2R10G10B10_UNORM_PACK32;
        case packKey(10, 10, 10, 2, Type::UINT): return isBgraSwizzle ? VK_FORMAT_A2B10G10R10_UINT_PACK32 : VK_FORMAT_A2R10G10B10_UINT_PACK32;
        case packKey(5, 5, 5, 1, Type::UNORM): return VK_FORMAT_B5G5R5A1_UNORM_PACK16;
        case packKey(11, 11, 10, 0, Type::UFLOAT): return VK_FORMAT_B10G11R11_UFLOAT_PACK32;

        default: return VK_FORMAT_UNDEFINED;
    }
}

uint32_t ResourceAllocator::processImage(Entity eImage) {
    ZoneScoped;
    assert(eImage.valid() && (eImage.contains<Image>()) && "Invalid model!");
    assert(mCommandBuffer && "ResourceAllocator uninitialized! (Make sure to not use the default constructor)");
    if(!eImage.contains<vk::Image>() && eImage.contains<Image>()) {
        auto &image = eImage.get<Image>();

        // if(image.bitmap.numComponents == 3)
        //     LOG_WARN("Making R32G32B32 texture2D \"{}\". Maybe change it to 32 bits or something...", image.path);

        vk::ImageCreateInfo ci{
            .usage = VK_IMAGE_USAGE_SAMPLED_BIT,
            .allocInfo = mAllocInfo,
            .commandBuffer = mCommandBuffer,
            .image = {
                .imageType = VK_IMAGE_TYPE_2D,
                .format = toVkFormat(image.format),
                .dimensions = {
                    .width = image.dimensions.width,
                    .height = image.dimensions.height,
                    .depth = image.dimensions.depth,
                    .arrayLayers = image.dimensions.arrayLayers,
                },
                .view = {
                    .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                    .viewType = VK_IMAGE_VIEW_TYPE_2D
                },
            },
            .data = image.pixels.data(),
        };

        if(eImage.contains<Texture>()) {
            auto &texture = eImage.get<Texture>();
            ci.name = texture.path;

            VkSamplerAddressMode addressMode = VK_SAMPLER_ADDRESS_MODE_REPEAT;
            switch(texture.addressMode) {
                case ImageAddressMode::Repeat: addressMode = VK_SAMPLER_ADDRESS_MODE_REPEAT; break;
                case ImageAddressMode::MirroredRepeat: addressMode = VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT; break;
                case ImageAddressMode::ClampToEdge: addressMode = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE; break;
                case ImageAddressMode::ClampToBorder: addressMode = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER; break;
                case ImageAddressMode::MirrorClampToEdge: addressMode = VK_SAMPLER_ADDRESS_MODE_MIRROR_CLAMP_TO_EDGE; break;
                default: LOG_WARN("Unknown address mode in {}!", eImage); break;
            }

            ci.image.sampler = {
                .magFilter = texture.linearSampling ? VK_FILTER_LINEAR : VK_FILTER_NEAREST,
                .minFilter = texture.linearSampling ? VK_FILTER_LINEAR : VK_FILTER_NEAREST,
                .mipmapMode = texture.linearSampling ? VK_SAMPLER_MIPMAP_MODE_NEAREST : VK_SAMPLER_MIPMAP_MODE_LINEAR,
                .addressModeU = addressMode,
                .addressModeV = addressMode,
                .addressModeW = addressMode,
                .anisotropyEnable = texture.linearSampling,
            };

            ci.image.dimensions.mipLevels = texture.numMipLevels;
        }

        eImage.emplace<vk::Image>(vk::makeImage(ci));
        auto const &index = eImage.emplace<ImageIndex>(static_cast<uint32_t>(mProcessedImages.get<ProcessedImages>().images.size()), mProcessedImages).index;
        eImage.name(ci.name);
        auto &images = mProcessedImages.get<ResourceAllocator::ProcessedImages>();
        images.images.emplace_back(eImage);
        images.indices[eImage] = index;
        images.imageInfos.emplace_back(eImage, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

        vk::insertImageMemoryBarrier(mCommandBuffer, eImage.get<vk::Image>().image, VK_ACCESS_TRANSFER_READ_BIT, VK_ACCESS_SHADER_READ_BIT,
            VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_TRANSFER_BIT,
            VK_PIPELINE_STAGE_ALL_GRAPHICS_BIT, { VK_IMAGE_ASPECT_COLOR_BIT, 0, ci.image.dimensions.mipLevels, 0, 1 });

        ++mProcessedCount;

        // LOG_TRACE("Allocated image e{} \"{}\" {}x{}, {} {} mips of type {} format {} usage {} filter {} address mode {}",
        //     eImage.id(),
        //     image.path,
        //     image.bitmap.size.x, image.bitmap.size.y,
        //     image.srgb ? "srgb" : "linear",
        //     image.numMipLevels,
        //     string_VkImageViewType(eImage.get<vk::Image>().createInfo.image.view.viewType),
        //     string_VkFormat(eImage.get<vk::Image>().createInfo.image.format),
        //     string_VkImageUsageFlags(eImage.get<vk::Image>().createInfo.usage),
        //     string_VkFilter(ci.image.sampler.minFilter),
        //     string_VkSamplerAddressMode(ci.image.sampler.addressModeU)
        // );
    }
    // TODO: cubemaps

    return eImage.get<ImageIndex>().index;
}
void ResourceAllocator::processModel(Entity eModel) {
    ZoneScoped;
    assert(eModel.valid() && eModel.contains<Model>() && "Invalid model!");
    if(eModel.contains<VulkanModel>())
        return;

    auto &model = eModel.get<Model>();
    eModel.emplace<VulkanModel>();
    auto &vulkanModel = eModel.get<VulkanModel>();
    for(uint i = 0; i < model.meshes.size(); ++i) {
        auto const &mesh = model.meshes[i];
        auto &vulkanMesh = vulkanModel.meshes.emplace_back();

        vulkanMesh.meshIndex = i;
        vulkanMesh.indexCount = mesh.geometry.indices.size();

        vulkanMesh.buffers = {
            .pos = vk::makeBuffer(mAllocInfo, mesh.geometry.positions, VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT | VK_BUFFER_USAGE_VERTEX_BUFFER_BIT),
            .attr = vk::makeBuffer(mAllocInfo, mesh.geometry.attributes,
                VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT | VK_BUFFER_USAGE_VERTEX_BUFFER_BIT),
            .idx = vk::makeBuffer(mAllocInfo, mesh.geometry.indices, VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT),
        };

        vulkanMesh.material.textures = {
            .albedo = processImage(Entity{ &eModel.reg(), mesh.material.textures.albedo }),
            .metallic = processImage(Entity{ &eModel.reg(), mesh.material.textures.metallic }),
            .roughness = processImage(Entity{ &eModel.reg(), mesh.material.textures.roughness }),
            .ambient = processImage(Entity{ &eModel.reg(), mesh.material.textures.ambient }),
            .normal = processImage(Entity{ &eModel.reg(), mesh.material.textures.normal }),
            .displacement = processImage(Entity{ &eModel.reg(), mesh.material.textures.displacement }),
        };

        vulkanMesh.material.properties = {
            .ambient = mesh.material.properties.ambient,
            .albedo = mesh.material.properties.albedo,
            .specular = mesh.material.properties.specular,
            .emission = mesh.material.properties.emission,
            .shininess = mesh.material.properties.shininess,
            .metallic = mesh.material.properties.metallic,
            .roughness = mesh.material.properties.roughness,
            .ior = mesh.material.properties.ior,
        };
    }
    ++mProcessedCount;
}
static VkFence createFence(VkDevice dev) {
    VkFence fence = nullptr;
    VkFenceCreateInfo fenceCI{
        .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
    };
    CHECK_VK_RES(vkCreateFence(dev, &fenceCI, nullptr, &fence));
    return fence;
}

ResourceAllocator::ResourceAllocator(vk::AllocationCreateInfo const &allocInfo, Registry &reg) {
    mAllocInfo = allocInfo;

    // VkCommandBufferAllocateInfo commandBufferAllocInfo{
    //     .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
    //     .commandPool = commandPool,
    //     .commandBufferCount = 1,
    // };
    // CHECK_VK_RES(vkAllocateCommandBuffers(mAllocInfo.device, &commandBufferAllocInfo, &mCommandBuffer));
    // mFence = createFence(mAllocInfo.device);
    // mQueue = queue;

    if(mProcessedImages.pReg() != &reg) {
        auto view = reg.view<ProcessedImages>();
        if(view.empty()) {
            mProcessedImages = reg.create<ProcessedImages>();
        } else {
            mProcessedImages = *view.begin();
        }
    }
}
ResourceAllocator::ResourceAllocator(ResourceAllocator &&o) {
    operator=(std::move(o));
}
ResourceAllocator &ResourceAllocator::operator=(ResourceAllocator &&o) {
    std::swap(mAllocInfo, o.mAllocInfo);
    std::swap(mCommandBuffer, o.mCommandBuffer);
    std::swap(mFence, o.mFence);
    std::swap(mQueue, o.mQueue);
    std::swap(mProcessedImages, o.mProcessedImages);
    std::swap(mProcessedCount, o.mProcessedCount);
    o.mFence = nullptr;
    return *this;
}
ResourceAllocator::~ResourceAllocator() {
    if(mFence && mAllocInfo.device) {
        vkDestroyFence(mAllocInfo.device, mFence, nullptr);
    }
}
// void ResourceAllocator::begin() {
//     assert(mProcessedCount == 0 && "Call end() before begin()");
//     VkCommandBufferBeginInfo beginInfo{ .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT };
//     CHECK_VK_RES(vkBeginCommandBuffer(mCommandBuffer, &beginInfo));
// }
// bool ResourceAllocator::end() {
//     if(mProcessedCount == 0) {
//         return false;
//     }
//     vkEndCommandBuffer(mCommandBuffer);

//     VkSubmitInfo submitInfo{
//         .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
//         .commandBufferCount = 1,
//         .pCommandBuffers = &mCommandBuffer,
//     };
//     CHECK_VK_RES(vkQueueSubmit(mQueue, 1, &submitInfo, mFence));
//     CHECK_VK_RES(vkWaitForFences(mAllocInfo.device, 1, &mFence, true, UINT64_MAX));
//     mProcessedCount = 0;
//     return true;
// }

void DescriptorManager::emplace(DescriptorWrite write) {
    assert(!write.imageInfo.empty() || !write.bufferInfo.empty());
    erase(write.dstPipeline, { write.dstSet, write.dstBinding }, write.dstFrame);
    mWrites.emplace_back(write);
    write.dstPipeline.try_emplace<ResourceDirty>();

    if(!mPipelines.contains(write.dstPipeline)) {
        ++write.dstPipeline.try_emplace<DescriptorResourceUsage>().usageCount;
    }
    ++mPipelines[write.dstPipeline];

    for(auto &info : write.imageInfo) {
        ++info.resource.try_emplace<DescriptorResourceUsage>().usageCount;
    }
    for(auto &info : write.bufferInfo) {
        ++info.resource.try_emplace<DescriptorResourceUsage>().usageCount;
    }
}
void DescriptorManager::erase(Entity pipeline, vk::DescriptorBinding binding, uint frame) {
    for(uint i = 0; i < mWrites.size(); ++i) {
        auto &write = mWrites[i];
        if(write.dstPipeline == pipeline && write.dstSet == binding.set && write.dstBinding == binding.binding && write.dstFrame == frame) {
            std::swap(write, mWrites.back());
            mWrites.pop_back();
            assert(mPipelines.contains(pipeline));
            auto &numResourcesInPipeline = mPipelines.at(pipeline);
            assert(numResourcesInPipeline != 0);
            --numResourcesInPipeline;
            if(numResourcesInPipeline == 0) {
                mPipelines.erase(pipeline);
                auto &usageCount = write.dstPipeline.get<DescriptorResourceUsage>().usageCount;
                assert(usageCount != 0);
                --usageCount;
                if(usageCount == 0) {
                    write.dstPipeline.erase<DescriptorResourceUsage>();
                }
            }
        }
    }
}
static void updateCounter(Entity e) {
    assert(e.valid());

    if(!e.contains<ResourceDirty>()) {
        return;
    }

    assert(e.contains<DescriptorResourceUsage>());
    auto &updateCount = e.get<ResourceDirty>().updateCount;
    auto const &usageCount = e.get<DescriptorResourceUsage>().usageCount;
    ++updateCount;
    if(updateCount == usageCount) {
        e.erase<ResourceDirty>();
    }
}
void DescriptorManager::update(uint frame) {
    ZoneScoped;
    std::map<Entity, std::vector<vk::DescriptorWrite>> writes;
    for(auto const &write : mWrites) {
        if(write.dstFrame != frame) {
            continue;
        }

        Entity ePipeline = write.dstPipeline;
        bool dirty = ePipeline.contains<ResourceDirty>();
        if(!dirty) {
            for(auto const &info : write.imageInfo) {
                if(info.resource.contains<ResourceDirty>()) {
                    dirty = true;
                    // LOG_TRACE("Resource {} is dirty!", Entity(info.resource));
                    break;
                }
            }
            for(auto const &info : write.bufferInfo) {
                if(info.resource.contains<ResourceDirty>()) {
                    // LOG_TRACE("Resource {} is dirty!", Entity(info.resource));
                    dirty = true;
                    break;
                }
            }
        }

        // if(std::ranges::distance(ePipeline.reg().view<ResourceDirty>()))
        //     LOG_TRACE("Pipeline {} dirty {}", ePipeline, dirty);

        if(!dirty) {
            continue;
        }

        vk::DescriptorWrite descWrite;
        descWrite.dstSet = write.dstSet;
        descWrite.dstBinding = write.dstBinding;
        descWrite.dstArrayElement = write.dstElement;
        descWrite.imageInfo.reserve(write.imageInfo.size());
        descWrite.bufferInfo.reserve(write.bufferInfo.size());

        for(auto const &info : write.imageInfo) {
            assert(info.resource.contains<vk::Image>() && "Invalid write!");
            auto &res = info.resource.get<vk::Image>();
            descWrite.imageInfo.emplace_back(VkDescriptorImageInfo{
                .sampler = res.sampler,
                .imageView = res.view,
                .imageLayout = info.layout,
            });
            updateCounter(info.resource);
        }
        for(auto const &info : write.bufferInfo) {
            assert(info.resource.contains<vk::Buffer>() && "Invalid write!");
            auto &res = info.resource.get<vk::Buffer>();
            descWrite.bufferInfo.emplace_back(VkDescriptorBufferInfo{
                .buffer = res.buffer,
                .offset = info.offset,
                .range = info.size,
            });
            updateCounter(info.resource);
        }

        writes[ePipeline].emplace_back(std::move(descWrite));
    }

    for(auto &[ePipeline, descWrites] : writes) {
        updateCounter(ePipeline);

        auto &pipeline = Entity(ePipeline).get<vk::Pipeline>();
        vkDeviceWaitIdle(pipeline.device);

        // Automatically checks if the required num of unsized descriptors is bigger.
        // clang-format off
        vk::allocateDescriptors(pipeline, {
            .numFrames = frame,
            .unsizedDescSize = std::max_element(descWrites.begin(), descWrites.end(), 
                [](auto const &lhs, auto const &rhs) { return lhs.size() < rhs.size(); })->size(),
        });
        // clang-format on
        vk::writeDescriptors(pipeline, descWrites, { }, frame);

        // Clean up dirty resources that don't have any descriptors.
        for(auto e : ePipeline.reg().view<ResourceDirty>(exclude<rg::ResourceUsage>())) {
            e.erase<ResourceDirty>();
        }
    }

    for(auto const &write : mWrites) {
        if(write.dstFrame != frame) {
            continue;
        }

        if(write.dstPipeline.contains<ResourceDirty>()) {
            Entity(write.dstPipeline).erase<ResourceDirty>();
        }

        for(auto const &info : write.imageInfo) {
            if(info.resource.contains<ResourceDirty>()) {
                Entity(info.resource).erase<ResourceDirty>();
            }
        }
        for(auto const &info : write.bufferInfo) {
            if(info.resource.contains<ResourceDirty>()) {
                Entity(info.resource).erase<ResourceDirty>();
            }
        }
    }
}
