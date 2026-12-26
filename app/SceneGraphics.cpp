#include "Scene.hpp"
#include "engine/renderer/RenderUtils.hpp"

namespace rg = egn::rg;
namespace vk = egn::vk;

void scene::TestScene::addCustomGraphics() {
    auto &builder = mRenderer->builder();

    struct GridPassData {
        egn::Entity pipeline;
        egn::Entity depth;
        egn::Entity out;
    };
    builder.addPass(rg::makePass<GridPassData>(
        "grid", VK_QUEUE_GRAPHICS_BIT,
        [&](rg::RenderPassBuilder &builder, void *) {
            egn::injectPass(builder, "main_image", "grid_main_image", egn::COLOR_ATTACHMENT_TRAITS);
            builder.addResourceRead({"gbuffer_depth", egn::DEPTH_STENCIL_ATTACHMENT_TRAITS});
        },
        [&](rg::RenderGraph const &result, GridPassData &passData, void *pRenderer) {
            egn::PassData &renderer = *static_cast<egn::PassData *>(pRenderer);
            passData.depth = result.getResource("gbuffer_depth");
            passData.out = result.getResource("grid_main_image");
            assert(passData.depth.valid());
            assert(passData.out.valid());
            if(!passData.pipeline.valid()) {
                passData.pipeline = egn::makePipeline(*renderer.registry, renderer.device->device, "Grid.glsl", {
                    .dynamicState = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR },
                    .input = {
                        .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP,
                    },
                    .attachments = {
                        .color = { getImageFormat(passData.out, egn::MAIN_IMAGE_INFO.imageInfo.format) },
                        .depth = renderer.depthFormat,
                    },
                    .depthStencil = {
                        .depthTestEnable = true,
                        .depthWriteEnable = false,
                        .depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL,
                    },
                    .rasterization = {
                        .cullMode = VK_CULL_MODE_NONE,
                    },
                    .blending = {
                        .attachments = {egn::ALPHA_BLENDING},
                    },
                });
            }
            assert(passData.pipeline.valid());
        },
        [&](VkCommandBuffer cb, GridPassData &passData, void *pRenderer) {
            egn::PassData &renderer = *static_cast<egn::PassData *>(pRenderer);
            auto const &pipeline = passData.pipeline.get<vk::Pipeline>();

            VkExtent2D extent = {
                passData.out.get<vk::Image>().createInfo.image.dimensions.width,
                passData.out.get<vk::Image>().createInfo.image.dimensions.height,
            };

            std::array<VkRenderingAttachmentInfo, 1> colorAttachmentInfos = {
                VkRenderingAttachmentInfo{
                    .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
                    .imageView = passData.out.get<vk::Image>().view,
                    .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                    .loadOp = VK_ATTACHMENT_LOAD_OP_LOAD,
                    .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
                    .clearValue{ .color{
                        { 0.0f, 0.0f, 0.0f, 0.0f },
                    } },
                },
            };

            VkRenderingAttachmentInfo depthAttachmentInfo{
                .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
                .imageView = passData.depth.get<vk::Image>().view,
                .imageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
                .loadOp = VK_ATTACHMENT_LOAD_OP_LOAD,
                .storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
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
            VkViewport vp = egn::getViewport(camera);
            VkRect2D scissor = egn::getScissor(camera);
            vkCmdSetViewport(cb, 0, 1, &vp);
            vkCmdSetScissor(cb, 0, 1, &scissor);

            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline.pipeline);

            struct PushConstants {
                glm::mat4 projMat;
                glm::mat4 viewMat;
                glm::vec3 cameraPosition;
            } pushConstants{
                .projMat = camera.projMat,
                .viewMat = camera.viewMat,
                .cameraPosition = glm::inverse(camera.viewMat)[3],
            };

            vkCmdPushConstants(cb,
                passData.pipeline.get<vk::Pipeline>().layout.layout,
                VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
                0,
                sizeof(pushConstants),
                &pushConstants);

            vkCmdDraw(cb, 4, 1, 0, 0);

            vkCmdEndRendering(cb);
        }
    ));
}
