#include "engine/renderer/SceneRenderer.hpp"
#include "engine/renderer/RenderUtils.hpp"
#include "engine/scene/Scene.hpp"
#include "engine/renderer/ResourceManager.hpp"

constexpr bool ENABLE_BONE_DEBUG = false;

using namespace egn;

struct gbuffer_data {
    Entity pipeline;

    // TODO: move this to separate pass.
    Entity debugBonePipeline;
    Entity debugBoneModel;

    Entity albedo;
    Entity position;
    Entity normal;
    Entity pbr;
    Entity depth;
};
struct lighting_data {
    Entity pipeline;

    Entity output;
};
struct swapchain_blit_data {
    Entity src;
    Entity target;
};

// What a mess!
struct egn::EngineRendererImpl {
    RenderGraphRenderer *renderGraph = nullptr;
    glm::uvec2 lastTargetDimensions{ 0 };
    vk::Device device;
    vk::RingBuffer uniformBuffer;
    DescriptorManager descManager;
    uint32_t lastImageCount = 0;
    Entity images;

    PassData passData;
};

static VkFormat getDepthFormat(VkPhysicalDevice dev) {
    VkFormat outFormat = VK_FORMAT_UNDEFINED;
    std::vector<VkFormat> depthFormatList{ VK_FORMAT_D32_SFLOAT_S8_UINT, VK_FORMAT_D24_UNORM_S8_UINT, VK_FORMAT_D16_UNORM_S8_UINT,
        VK_FORMAT_D32_SFLOAT, VK_FORMAT_D16_UNORM };
    for(VkFormat &format : depthFormatList) {
        VkFormatProperties2 formatProperties{ .sType = VK_STRUCTURE_TYPE_FORMAT_PROPERTIES_2 };
        vkGetPhysicalDeviceFormatProperties2(dev, format, &formatProperties);
        if(formatProperties.formatProperties.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT) {
            outFormat = format;
            break;
        }
    }
    if(outFormat == VK_FORMAT_UNDEFINED) {
        LOG_ERROR("Failed to pick depth image format!");
        outFormat = depthFormatList.at(0);
    }

    return outFormat;
}
static glm::mat4 getTransform(Entity e) {
    return e.contains<egn::Transform3D>() ? e.get<egn::Transform3D>().getMat() : glm::mat4{ 1.0f };
}

static void setupGBufferPass(egn::rg::RenderPassBuilder &builder, void *pRenderer) {
    PassData &renderer = *static_cast<PassData *>(pRenderer);
    builder->addResource("gbuffer_render_albedo", rg::RenderGraphImageCreateInfo{
        .imageInfo = {
            .format = VK_FORMAT_R8G8B8A8_UNORM,
            .view = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT},
        },
        .resizeToTarget = true,
    });
    builder->addResource("gbuffer_render_position", rg::RenderGraphImageCreateInfo{
        .imageInfo = {
            .format = VK_FORMAT_R8G8B8A8_UNORM,
            .view = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT},
        },
        .resizeToTarget = true,
    });
    builder->addResource("gbuffer_render_normal", rg::RenderGraphImageCreateInfo{
        .imageInfo = {
            .format = VK_FORMAT_R16G16B16A16_SFLOAT,
            .view = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT},
        },
        .resizeToTarget = true,
    });
    builder->addResource("gbuffer_render_pbr", rg::RenderGraphImageCreateInfo{
        .imageInfo = {
            .format = VK_FORMAT_R8G8B8A8_UNORM,
            .view = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT},
        },
        .resizeToTarget = true,
    });
    builder->addResource("gbuffer_render_depth", rg::RenderGraphImageCreateInfo {
        .imageInfo = { 
            .format = renderer.depthFormat,
            .view = { .aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT }, 
        },
        .resizeToTarget = true, 
    });

    builder.addResourceWrite({ "gbuffer_render_albedo", egn::COLOR_ATTACHMENT_TRAITS });
    builder.addResourceWrite({ "gbuffer_render_position", egn::COLOR_ATTACHMENT_TRAITS });
    builder.addResourceWrite({ "gbuffer_render_normal", egn::COLOR_ATTACHMENT_TRAITS });
    builder.addResourceWrite({ "gbuffer_render_pbr", egn::COLOR_ATTACHMENT_TRAITS });
    builder.addResourceWrite({ "gbuffer_render_depth", egn::DEPTH_STENCIL_ATTACHMENT_TRAITS });

    // Use these as inputs.
    // New passes can override these aliases to add post processing to the gbuffer.
    builder->addAliasResource("gbuffer_albedo", "gbuffer_render_albedo");
    builder->addAliasResource("gbuffer_position", "gbuffer_render_position");
    builder->addAliasResource("gbuffer_normal", "gbuffer_render_normal");
    builder->addAliasResource("gbuffer_pbr", "gbuffer_render_pbr");
    builder->addAliasResource("gbuffer_depth", "gbuffer_render_depth");
}
static void compileGBufferPass(egn::rg::RenderGraph const &res, gbuffer_data &passData, void *pRenderer) {
    PassData &renderer = *static_cast<PassData *>(pRenderer);
    if(!passData.pipeline.valid()) {
        passData.pipeline = makePipeline(*renderer.registry, renderer.device->device, "deferred/gbuffer.glsl", {
            .dynamicState = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR},
            .input = {
                .bindings = {
                    {0, sizeof(glm::vec3), VK_VERTEX_INPUT_RATE_VERTEX},
                    {1, sizeof(egn::Mesh::Geometry::Attributes), VK_VERTEX_INPUT_RATE_VERTEX},
                },
                .attributes = {
                    {0, 0, VK_FORMAT_R32G32B32_SFLOAT,    0}, // pos
                    {1, 1, VK_FORMAT_R32G32_SFLOAT,       offsetof(egn::Mesh::Geometry::Attributes, uv)},
                    {2, 1, VK_FORMAT_R32G32B32_SFLOAT,    offsetof(egn::Mesh::Geometry::Attributes, normal)},
                    {3, 1, VK_FORMAT_R32G32B32_SFLOAT,    offsetof(egn::Mesh::Geometry::Attributes, tangent)},
                    {4, 1, VK_FORMAT_R32G32B32A32_SINT,   offsetof(egn::Mesh::Geometry::Attributes, boneIDs)},
                    {5, 1, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(egn::Mesh::Geometry::Attributes, weights)},
                },
            },
            .attachments = {
                //        albedo                    position                  normal                         pbr
                .color = {VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_R16G16B16A16_SFLOAT, VK_FORMAT_R8G8B8A8_UNORM},
                .depth = renderer.depthFormat,
            },
            .depthStencil = {
                .depthTestEnable = true, 
                .depthWriteEnable = true
            },
            .rasterization = {
                .cullMode = VK_CULL_MODE_BACK_BIT,
                .frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE
            },
            .blending = {
                .attachments = { ALPHA_BLENDING },
            }
        }, { 
            .unsizedDescriptors = { { 0, 0 } }, 
            .descriptorBindingFlags = {{{0, 0}, VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT | VK_DESCRIPTOR_BINDING_UPDATE_UNUSED_WHILE_PENDING_BIT}}, 
            .descriptorSetFlags = {{0, VK_DESCRIPTOR_SET_LAYOUT_CREATE_UPDATE_AFTER_BIND_POOL_BIT}},
        });
    }

    if(ENABLE_BONE_DEBUG && !passData.debugBonePipeline.valid()) {
        ModelLoader loader(*renderer.registry);
        passData.debugBoneModel = Entity(renderer.registry, loader.loadFromFile("assets/models/vector.glb"));
        passData.debugBonePipeline = makePipeline(*renderer.registry, renderer.device->device, "DebugBone.glsl", {
            .dynamicState = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR},
            .input = {
                .bindings = {
                    {0, sizeof(glm::vec3), VK_VERTEX_INPUT_RATE_VERTEX},
                    {1, sizeof(egn::Mesh::Geometry::Attributes), VK_VERTEX_INPUT_RATE_VERTEX},
                },
                .attributes = {
                    {0, 0, VK_FORMAT_R32G32B32_SFLOAT, 0}, // pos
                    {1, 1, VK_FORMAT_R32G32B32_SFLOAT, offsetof(egn::Mesh::Geometry::Attributes, normal)},
                },
            },
            .attachments = {
                //        albedo                    position                  normal                         pbr
                .color = {VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_R16G16B16A16_SFLOAT, VK_FORMAT_R8G8B8A8_UNORM},
                .depth = renderer.depthFormat,
            },
            .depthStencil = {
                .depthTestEnable = false, 
                .depthWriteEnable = true
            },
            .rasterization = {
                .cullMode = VK_CULL_MODE_BACK_BIT,
                .frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE
            },
            .blending = {
                .attachments = { ALPHA_BLENDING },
            }
        });
    }

    assert(passData.pipeline.valid());

    if(renderer.images) {
        renderer.descManager->emplace({
            .dstPipeline = passData.pipeline,
            .dstSet = 0,
            .dstBinding = 0,
            .dstFrame = 0,
            .imageInfo = renderer.images.get<ResourceAllocator::ProcessedImages>().imageInfos,
        });
        LOG_VAR(renderer.images.get<ResourceAllocator::ProcessedImages>().images.size());
    }

    passData.albedo = res.getResource("gbuffer_render_albedo");
    passData.position = res.getResource("gbuffer_render_position");
    passData.normal = res.getResource("gbuffer_render_normal");
    passData.pbr = res.getResource("gbuffer_render_pbr");
    passData.depth = res.getResource("gbuffer_render_depth");
}
static void runGBufferPass(VkCommandBuffer cb, gbuffer_data &passData, void *pRenderer) {
    PassData &renderer = *static_cast<PassData *>(pRenderer);

    auto const &albedo = passData.albedo.get<vk::Image>();
    auto const &position = passData.position.get<vk::Image>();
    auto const &normal = passData.normal.get<vk::Image>();
    auto const &pbr = passData.pbr.get<vk::Image>();
    auto const &depth = passData.depth.get<vk::Image>();

    auto const &pipeline = passData.pipeline.get<vk::Pipeline>();

    VkExtent2D extent = { passData.position.get<vk::Image>().createInfo.image.dimensions.width,
        passData.position.get<vk::Image>().createInfo.image.dimensions.height };

    std::array<VkRenderingAttachmentInfo, 4> colorAttachmentInfos = {
        VkRenderingAttachmentInfo{
            .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
            .imageView = albedo.view,
            .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
            .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
            .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
            .clearValue{ .color{ { 0.0f, 0.0f, 0.2f, 1.0f } } },
        },
        VkRenderingAttachmentInfo{
            .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
            .imageView = position.view,
            .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
            .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
            .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
            .clearValue{ .color{ { 0.0f, 0.0f, 0.0f, 0.0f } } },
        },
        VkRenderingAttachmentInfo{
            .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
            .imageView = normal.view,
            .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
            .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
            .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
            .clearValue{ .color{ { 0.5f, 0.5f, 0.5f, 0.0f } } },
        },
        VkRenderingAttachmentInfo{
            .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
            .imageView = pbr.view,
            .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
            .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
            .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
            .clearValue{ .color{ { 0.0f, 0.0f, 0.0f, 0.0f } } },
        },
    };
    VkRenderingAttachmentInfo depthAttachmentInfo{
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = depth.view,
        .imageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
        .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .clearValue = { .depthStencil = { 1.0f, 0 } },
    };

    VkRenderingInfo renderingInfo{
        .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
        .renderArea = {
            .offset = {0, 0},
            .extent = extent,
        },
        .layerCount = 1,
        .colorAttachmentCount = colorAttachmentInfos.size(),
        .pColorAttachments = colorAttachmentInfos.data(),
        .pDepthAttachment = &depthAttachmentInfo,
    };

    vkCmdBeginRendering(cb, &renderingInfo);

    auto const &camera = renderer.camera.get<egn::Camera3D>();
    VkViewport vp = getViewport(camera);
    VkRect2D scissor = getScissor(camera);
    vkCmdSetViewport(cb, 0, 1, &vp);
    vkCmdSetScissor(cb, 0, 1, &scissor);

    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline.pipeline);
    vk::bindDescriptorSet(cb, pipeline, 0);

    struct ModelData {
        glm::mat4 modelMat;
        glm::mat4 normMat;
        egn::VulkanMaterial material;
        VkDeviceAddress boneData = 0;
        bool animated = false;
    };
    struct UniformBuffer {
        glm::mat4 projMat;
        glm::mat4 viewMat;
    };

    std::map<std::pair<egn::Entity, uint>, std::vector<ModelData>> instanceData;

    UniformBuffer uBufferData{
        .projMat = camera.projMat,
        .viewMat = camera.viewMat,
    };
    VkDeviceAddress uniformBufferAddress = pushUniform(*renderer.uniformBuffer, uBufferData, renderer.frameIndex, 16);

    for(auto eInstance : renderer.registry->view<egn::ModelInstance>()) {
        auto const &instance = eInstance.get<egn::ModelInstance>();
        if(!instance.eModel.valid()) {
            LOG_ERROR("Model instance e has invalid eModel {}", eInstance, instance.eModel);
            continue;
        }
        if(!instance.eModel.contains<egn::VulkanModel>()) {
            LOG_ERROR("Model {} doesent have VulkanModel component!", instance.eModel);
            continue;
        }

        auto &model = instance.eModel.get<egn::VulkanModel>();

        for(uint i = 0; i < model.meshes.size(); ++i) {
            ModelData &modelData = instanceData[{ instance.eModel, i }].emplace_back();
            auto const &mesh = model.meshes[i];

            modelData.modelMat = getTransform(eInstance) * getTransform(instance.eModel);
            modelData.normMat = glm::transpose(glm::inverse(glm::mat3(modelData.modelMat)));
            modelData.material = mesh.material;
            if(eInstance.contains<CurrentAnimation>()) {
                modelData.boneData = pushUniform(*renderer.uniformBuffer, eInstance.get<CurrentAnimation>().boneMatrices, renderer.frameIndex, 16);
                modelData.animated = true;
            }
        }
    }

    for(auto const &[eMesh, data] : instanceData) {
        auto const &[eModel, index] = eMesh;
        auto const &meh = eModel.get<egn::VulkanModel>().meshes[index];

        VkDeviceSize vOffset = 0;
        vkCmdBindVertexBuffers(cb, 0, 1, &meh.buffers.pos.buffer, &vOffset);
        vkCmdBindVertexBuffers(cb, 1, 1, &meh.buffers.attr.buffer, &vOffset);
        vkCmdBindIndexBuffer(cb, meh.buffers.idx.buffer, 0, VK_INDEX_TYPE_UINT32);

        struct PushConstants {
            VkDeviceAddress uBuffer;
            VkDeviceAddress instanceData;
        } pushConstants;
        pushConstants.uBuffer = uniformBufferAddress;
        pushConstants.instanceData = pushUniform(*renderer.uniformBuffer, data, renderer.frameIndex, 16);

        vkCmdPushConstants(cb,
            pipeline.layout.layout,
            VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
            0,
            sizeof(pushConstants),
            &pushConstants);

        vkCmdDrawIndexed(cb, meh.indexCount, data.size(), 0, 0, 0);
    }

    if(passData.debugBonePipeline.valid()) {
        assert(passData.debugBoneModel.valid() && passData.debugBoneModel.contains<VulkanModel>());
        auto &meh = passData.debugBoneModel.get<VulkanModel>().meshes[0];

        std::vector<glm::mat4> bones;
        for(auto e : renderer.registry->view<ModelInstance, CurrentAnimation>()) {
            for(auto const &bone : e.get<CurrentAnimation>().boneMatrices) {
                bones.emplace_back(bone * getTransform(e) * getTransform(e.get<ModelInstance>().eModel) *
                                   glm::inverse(getTransform(e.get<ModelInstance>().eModel)));
            }
        }

        vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, passData.debugBonePipeline.get<vk::Pipeline>().pipeline);

        struct PushConstants {
            VkDeviceAddress boneData;
            VkDeviceAddress uBuffer;
        } pushConstants;
        pushConstants.uBuffer = uniformBufferAddress;
        pushConstants.boneData = pushUniform(*renderer.uniformBuffer, bones, renderer.frameIndex, 16);

        vkCmdPushConstants(cb,
            pipeline.layout.layout,
            VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
            0,
            sizeof(pushConstants),
            &pushConstants);

        VkDeviceSize vOffset = 0;
        vkCmdBindVertexBuffers(cb, 0, 1, &meh.buffers.pos.buffer, &vOffset);
        vkCmdBindVertexBuffers(cb, 1, 1, &meh.buffers.attr.buffer, &vOffset);
        vkCmdBindIndexBuffer(cb, meh.buffers.idx.buffer, 0, VK_INDEX_TYPE_UINT32);

        vkCmdDrawIndexed(cb, meh.indexCount, bones.size(), 0, 0, 0);
    }

    vkCmdEndRendering(cb);
}

static void setupLightingPass(egn::rg::RenderPassBuilder &builder, void *) {
    builder->addResource("lighting_out", MAIN_IMAGE_INFO);
    builder.addResourceRead({ "gbuffer_albedo", SHADER_COLOR_READ_TRAITS });
    builder.addResourceRead({ "gbuffer_position", SHADER_COLOR_READ_TRAITS });
    builder.addResourceRead({ "gbuffer_normal", SHADER_COLOR_READ_TRAITS });
    builder.addResourceRead({ "gbuffer_pbr", SHADER_COLOR_READ_TRAITS });
    builder.addResourceWrite({ "lighting_out", COLOR_ATTACHMENT_TRAITS });

    builder->addAliasResource("main_image", "lighting_out");
}
static void compileLightingPass(egn::rg::RenderGraph const &res, lighting_data &data, void *pRenderer) {
    PassData &renderer = *static_cast<PassData *>(pRenderer);

    if(!data.pipeline.valid()) {
        data.pipeline = makePipeline(*renderer.registry, renderer.device->device, "deferred/lighting.slang", {
            .dynamicState = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR },
            .attachments = {
                .color = { egn::MAIN_IMAGE_INFO.imageInfo.format },
                .depth = renderer.depthFormat,
            },
            .blending = {
                .attachments = {NO_BLENDING},
            },
        }, {
            .dynamicDescriptors = { { .set = 1, .binding = 0 } },
        });

        renderer.descManager->emplace({
            .dstPipeline = data.pipeline,
            .dstSet = 0,
            .dstBinding = 0,
            .dstFrame = 0,
            .imageInfo = { {
                .resource = res.getResource("gbuffer_albedo"),
                .layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
            } },
        });
        renderer.descManager->emplace({
            .dstPipeline = data.pipeline,
            .dstSet = 0,
            .dstBinding = 1,
            .dstFrame = 0,
            .imageInfo = { {
                .resource = res.getResource("gbuffer_position"),
                .layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
            } },
        });
        renderer.descManager->emplace({
            .dstPipeline = data.pipeline,
            .dstSet = 0,
            .dstBinding = 2,
            .dstFrame = 0,
            .imageInfo = { {
                .resource = res.getResource("gbuffer_normal"),
                .layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
            } },
        });
        renderer.descManager->emplace({
            .dstPipeline = data.pipeline,
            .dstSet = 0,
            .dstBinding = 3,
            .dstFrame = 0,
            .imageInfo = { {
                .resource = res.getResource("gbuffer_pbr"),
                .layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
            } },
        });
    }
    assert(data.pipeline.valid());

    data.output = res.getResource("lighting_out");
}
static void runLightingPass(VkCommandBuffer cb, lighting_data &passData, void *pRenderer) {
    PassData &renderer = *static_cast<PassData *>(pRenderer);
    auto const &pipeline = passData.pipeline.get<vk::Pipeline>();

    VkExtent2D extent = { passData.output.get<vk::Image>().createInfo.image.dimensions.width,
        passData.output.get<vk::Image>().createInfo.image.dimensions.height };

    std::array<VkRenderingAttachmentInfo, 1> colorAttachmentInfos = {
        VkRenderingAttachmentInfo{ .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
            .imageView = passData.output.get<vk::Image>().view,
            .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
            .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
            .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
            .clearValue{ .color{ { 0.0f, 0.0f, 0.0f, 0.0f } } } },
    };

    VkRenderingInfo renderingInfo{
        .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
        .renderArea = {
            .offset = {0, 0},
            .extent = extent,
        },
        .layerCount = 1,
        .colorAttachmentCount = colorAttachmentInfos.size(),
        .pColorAttachments = colorAttachmentInfos.data(),
        .pDepthAttachment = nullptr,
    };

    vkCmdBeginRendering(cb, &renderingInfo);

    auto const &camera = renderer.camera.get<egn::Camera3D>();
    VkViewport vp = getViewport(camera);
    VkRect2D scissor = getScissor(camera);
    vkCmdSetViewport(cb, 0, 1, &vp);
    vkCmdSetScissor(cb, 0, 1, &scissor);

    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline.pipeline);
    vk::bindDescriptorSet(cb, pipeline, 0, 0);

    struct PushConstants {
        // Inverted
        glm::mat4 projMat;
        glm::mat4 viewMat;
    } pushConstants{
        .projMat = glm::inverse(camera.projMat),
        .viewMat = glm::inverse(camera.viewMat),
    };

    vkCmdPushConstants(cb,
        pipeline.layout.layout,
        VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
        0,
        sizeof(pushConstants),
        &pushConstants);

    vkCmdDraw(cb, 3, 1, 0, 0);

    vkCmdEndRendering(cb);
}

static void setupBlitPass(egn::rg::RenderPassBuilder &builder, void *) {
    builder.addResourceRead({ "main_image", TRANSFER_SRC_TRAITS });
    builder.addResourceWrite({ "target", TRANSFER_DST_TRAITS });
}
static void compileBlitPass(egn::rg::RenderGraph const &res, swapchain_blit_data &passData, void *) {
    passData.target = res.getResource("target");
    passData.src = res.getResource("main_image");
}
static void runBlitPass(VkCommandBuffer cb, swapchain_blit_data &passData, void *) {
    assert(passData.target);
    auto const &src = passData.src.get<vk::Image>();
    auto const &dst = passData.target.get<vk::Image>();

    VkImageBlit2 region{
        .sType = VK_STRUCTURE_TYPE_IMAGE_BLIT_2,
        .srcSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 },
        .srcOffsets = { 
            { 0, 0, 0 }, 
            { static_cast<int32_t>(src.createInfo.image.dimensions.width), static_cast<int32_t>(src.createInfo.image.dimensions.height), 1 }, 
        },
        .dstSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 },
        .dstOffsets = { 
            { 0, 0, 0 }, 
            { static_cast<int32_t>(dst.createInfo.image.dimensions.width), static_cast<int32_t>(dst.createInfo.image.dimensions.height), 1, }, 
        },
    };
    VkBlitImageInfo2 blit{
        .sType = VK_STRUCTURE_TYPE_BLIT_IMAGE_INFO_2,
        .srcImage = src.image,
        .srcImageLayout = TRANSFER_SRC_TRAITS.imageTraits.layout,
        .dstImage = dst.image,
        .dstImageLayout = TRANSFER_DST_TRAITS.imageTraits.layout,
        .regionCount = 1,
        .pRegions = &region,
        .filter = VK_FILTER_NEAREST,
    };
    vkCmdBlitImage2(cb, &blit);

    // Prepare for presentation
    vk::insertImageMemoryBarrier(cb,
        dst.image,
        TRANSFER_DST_TRAITS.access,
        0,
        TRANSFER_DST_TRAITS.imageTraits.layout,
        VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
        TRANSFER_DST_TRAITS.stages,
        VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT);
}

egn::SceneRenderer::SceneRenderer(Registry &reg, vk::Device const &device) {
    mImpl = new EngineRendererImpl();

    mImpl->device = device;
    mImpl->passData.device = &mImpl->device;
    mImpl->passData.registry = &reg;
    vk::AllocationCreateInfo const ALLOCATION_INFO{
        .device = mImpl->device.device,
        .physicalDevice = mImpl->device.physicalDevice,
        .allocator = mImpl->device.vma,
        .sharingMode = mImpl->device.queueFamilies.uniqueFamilies.size() == 1 ? VK_SHARING_MODE_EXCLUSIVE : VK_SHARING_MODE_CONCURRENT,
    };

    // clang-format off
    mImpl->uniformBuffer = vk::RingBuffer(reg, {
        .usage = VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
        .allocInfo = ALLOCATION_INFO,
        .size = static_cast<uint32_t>(32 * 1e6), // 64MB
        .map = true,
        .name = "scene_uniform_buffer",
    });
    // clang-format on
    mImpl->passData.uniformBuffer = &mImpl->uniformBuffer;

    mImpl->descManager = DescriptorManager();
    mImpl->passData.descManager = &mImpl->descManager;

    assert(reg.view<ResourceAllocator::ProcessedImages>().smallSize() == 1);
    mImpl->images = *reg.view<ResourceAllocator::ProcessedImages>().begin();
    mImpl->passData.depthFormat = getDepthFormat(device.physicalDevice);

    builder().setAllocInfo(ALLOCATION_INFO, reg);
    builder().setQueueFamilies(device.queueFamilies);
    builder().resource().addResource("target", rg::RenderGraphExternalResourceInfo{ });

    builder().addPass(rg::makePass<gbuffer_data>("gbuffer", VK_QUEUE_GRAPHICS_BIT, setupGBufferPass, compileGBufferPass, runGBufferPass));
    builder().addPass(rg::makePass<lighting_data>("lighting", VK_QUEUE_GRAPHICS_BIT, setupLightingPass, compileLightingPass, runLightingPass));
    builder().addPass(rg::makePass<swapchain_blit_data>("target_blit", VK_QUEUE_TRANSFER_BIT, setupBlitPass, compileBlitPass, runBlitPass));

    setData(&mImpl->passData);
    mImpl->renderGraph = this;
}
egn::SceneRenderer::SceneRenderer(SceneRenderer &&o) {
    operator=(std::move(o));
}
egn::SceneRenderer &egn::SceneRenderer::operator=(SceneRenderer &&o) {
    std::swap(mImpl, o.mImpl);
    mImpl->renderGraph = this;
    setData(&mImpl->passData);
    return *this;
}
egn::SceneRenderer::~SceneRenderer() {
    if(mImpl) {
        delete mImpl;
    }
}

void egn::SceneRenderer::setCamera(RestrictedEntity<Camera3D> camera) {
    mImpl->passData.camera = camera;
}

static void resizeRenderGraph(rg::RenderGraph const &renderGraph, Entity target) {
    ZoneScoped;
    std::unordered_set<Entity> toResize;
    for(auto const &passName : renderGraph.getPassStack()) {
        auto pass = renderGraph.getPass(passName);
        assert(pass);
        for(auto const &info : pass->reads) {
            auto entity = renderGraph.getResource(info.name);
            if(!entity) {
                LOG_WARN("Invalid render graph resource {} when resizing!", entity);
                continue;
            }

            if(entity.contains<rg::ResizeToTarget>()) {
                toResize.emplace(entity);
            }
        }
        for(auto const &info : pass->writes) {
            auto entity = renderGraph.getResource(info.name);
            if(!entity) {
                LOG_WARN("Invalid render graph resource {} when resizing!", entity);
                continue;
            }

            if(entity.contains<rg::ResizeToTarget>()) {
                toResize.emplace(entity);
            }
        }
    }

    auto dimensions = target.get<vk::Image>().createInfo.image.dimensions;
    for(Entity e : toResize) {
        if(e == target) {
            continue;
        }

        if(!e.contains<vk::Image>() && e.contains<vk::ImageCreateInfo>()) {
            auto &ci = e.get<vk::ImageCreateInfo>();
            auto const &ratio = e.get<rg::ResizeToTarget>().ratio;
            ci.image.dimensions = dimensions;
            ci.image.dimensions.width *= ratio.x;
            ci.image.dimensions.height *= ratio.y;
            e.emplace<vk::Image>(vk::makeImage(ci));
            e.erase<vk::ImageCreateInfo>();
            e.try_emplace<ResourceDirty>();
            LOG_TRACE("Making image {} {}x{} with target {}.", e, ci.image.dimensions.width, ci.image.dimensions.height, target);
            continue;
        }

        assert(e.contains<vk::Image>());
        auto &image = e.get<vk::Image>();
        assert(image.valid());

        auto &dstDimensions = image.createInfo.image.dimensions;
        if(dstDimensions == dimensions) {
            continue;
        }

        auto const &ratio = e.get<rg::ResizeToTarget>().ratio;
        vk::destroy(image);
        dstDimensions = dimensions;
        dstDimensions.width *= ratio.x;
        dstDimensions.height *= ratio.y;
        LOG_TRACE("Resizing image {} {}x{} to target {}.", e, dstDimensions.width, dstDimensions.height, target);
        image = vk::makeImage(image.createInfo);
        e.try_emplace<ResourceDirty>();
    }
}
void egn::SceneRenderer::preFrame(RestrictedEntity<vk::Image> target, uint frameIndex, float dt) {
    ZoneScoped;
    assert(getRenderGraph().valid() && "Forgot to build?");
    mImpl->passData.images = mImpl->images.get<ResourceAllocator::ProcessedImages>().images.size() == mImpl->lastImageCount ? INVALID_ENTITY :
                                                                                                                              mImpl->images;
    RenderGraphRenderer::preFrame(target, frameIndex, dt);

    auto &reg = *mImpl->passData.registry;
    mImpl->passData.frameIndex = frameIndex;
    mImpl->passData.deltatime = dt;

    if(mImpl->lastTargetDimensions != glm::uvec2(target->createInfo.image.dimensions.width, target->createInfo.image.dimensions.height)) {
        resizeRenderGraph(getRenderGraph(), target);
    }

    if(std::ranges::distance(reg.view<egn::ResourceDirty>()))
        LOG_TRACE("{} resources are dirty! {}", std::ranges::distance(reg.view<egn::ResourceDirty>()), reg.view<egn::ResourceDirty>());

    mImpl->passData.uniformBuffer->free(frameIndex);

    // Only one frame in descriptor sets (currently).
    mImpl->passData.descManager->update(0 /* frameIndex */);
}
// A BACKWARDS 360?!? No- NO, HOW IS THIS POSSIBLE!???
void egn::SceneRenderer::render(CommandBuffers &commandBuffers) {
    ZoneScoped;
    RenderGraphRenderer::render(commandBuffers);
    mImpl->lastImageCount = mImpl->images.get<ResourceAllocator::ProcessedImages>().images.size();
}
