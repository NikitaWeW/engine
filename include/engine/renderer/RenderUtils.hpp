#pragma once
#include "engine/core/RenderGraph.hpp"
#include "engine/scene/Scene.hpp"

namespace egn {

VkPipelineColorBlendAttachmentState constexpr ALPHA_BLENDING{
    .blendEnable = true,
    .srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA,
    .dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
    .colorBlendOp = VK_BLEND_OP_ADD,
    .srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE,
    .dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO,
    .alphaBlendOp = VK_BLEND_OP_ADD,
    .colorWriteMask = 0xFF,
};
VkPipelineColorBlendAttachmentState constexpr ADDITIVE_BLENDING{
    .blendEnable = true,
    .srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA,
    .dstColorBlendFactor = VK_BLEND_FACTOR_ONE,
    .colorBlendOp = VK_BLEND_OP_ADD,
    .srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE,
    .dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO,
    .alphaBlendOp = VK_BLEND_OP_ADD,
    .colorWriteMask = 0xFF,
};
VkPipelineColorBlendAttachmentState constexpr NO_BLENDING{
    .blendEnable = false,
    .colorWriteMask = 0xFF,
};

rg::ResourceTraits constexpr COLOR_ATTACHMENT_TRAITS{
    .imageTraits = {
        .usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
        .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1},
        .layout = VK_IMAGE_LAYOUT_ATTACHMENT_OPTIMAL,
    },
    .access = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
    .stages = VK_PIPELINE_STAGE_2_ALL_GRAPHICS_BIT,
};
rg::ResourceTraits constexpr DEPTH_STENCIL_ATTACHMENT_TRAITS{
    .imageTraits = {
        .usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
        .subresourceRange = {VK_IMAGE_ASPECT_DEPTH_BIT, 0, 1, 0, 1},
        .layout = VK_IMAGE_LAYOUT_ATTACHMENT_OPTIMAL,
    },
    .access = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
    .stages = VK_PIPELINE_STAGE_2_ALL_GRAPHICS_BIT,
};
rg::ResourceTraits constexpr SHADER_COLOR_READ_TRAITS{
    .bufferTraits = {
        .usage = VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
    },
    .imageTraits = {
        .usage = VK_IMAGE_USAGE_SAMPLED_BIT,
        .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1},
        .layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
    },
    .access = VK_ACCESS_2_SHADER_READ_BIT,
    .stages = VK_PIPELINE_STAGE_2_ALL_GRAPHICS_BIT,
};
rg::ResourceTraits constexpr SHADER_DEPTH_READ_TRAITS{
    .bufferTraits = {
        .usage = VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
    },
    .imageTraits = {
        .usage = VK_IMAGE_USAGE_SAMPLED_BIT,
        .subresourceRange = {VK_IMAGE_ASPECT_DEPTH_BIT, 0, 1, 0, 1},
        .layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
    },
    .access = VK_ACCESS_2_SHADER_READ_BIT,
    .stages = VK_PIPELINE_STAGE_2_ALL_GRAPHICS_BIT,
};
rg::ResourceTraits constexpr TRANSFER_SRC_TRAITS{
    .imageTraits = {
        .usage = VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
        .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1},
        .layout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
    },
    .access = VK_ACCESS_2_TRANSFER_READ_BIT,
    .stages = VK_PIPELINE_STAGE_2_TRANSFER_BIT,
};
rg::ResourceTraits constexpr TRANSFER_DST_TRAITS{
    .imageTraits = {
        .usage = VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
        .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1},
        .layout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
    },
    .access = VK_ACCESS_2_TRANSFER_WRITE_BIT,
    .stages = VK_PIPELINE_STAGE_2_TRANSFER_BIT,
};
rg::ResourceTraits constexpr NO_BARRIER_TRAITS{ };
rg::RenderGraphImageCreateInfo constexpr MAIN_IMAGE_INFO{
    .imageInfo = {
        .format = VK_FORMAT_R16G16B16A16_SFLOAT,
        .view = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT},
    },
    .resizeToTarget = true,
};

template <typename T> inline uint64_t pushUniform(vk::RingBuffer &uniformBuffer, T const &data, uint frame, uint alignment = 16) {
    uint64_t offset = uniformBuffer.request(sizeof(data), frame, alignment);
    std::memcpy(static_cast<char *>(uniformBuffer.getBuffer()->hostAddress) + offset, &data, sizeof(data));
    offset += uniformBuffer.getBuffer()->deviceAddress;
    return offset;
}
template <std::ranges::range T> inline uint64_t pushUniform(vk::RingBuffer &uniformBuffer, T const &data, uint frame, uint alignment = 16) {
    uint32_t size = std::ranges::size(data) * sizeof(*std::ranges::data(data));
    uint64_t offset = uniformBuffer.request(size, frame, alignment);
    std::memcpy(static_cast<char *>(uniformBuffer.getBuffer()->hostAddress) + offset, std::ranges::data(data), size);
    offset += uniformBuffer.getBuffer()->deviceAddress;
    return offset;
}
enum class ShaderType { Glsl, Slang, Auto };
Entity makePipeline(Registry &reg, VkDevice device, std::string_view shaderPath, vk::GraphicsPipelineCreateInfo const &ci,
    vk::PipelineLayoutCreateInfo layout = { }, ShaderType shaderType = ShaderType::Auto);

inline void injectPass(rg::RenderPassBuilder &builder, std::string const &src, std::string const &dst, rg::ResourceTraits const &traits) {
    auto target = builder->getAliasResources().contains(src) ? builder->getAliasResources().at(src) : src;
    builder->addAliasResource(dst, target);
    builder.addResourceRead({ target, NO_BARRIER_TRAITS });
    builder.addResourceWrite({ dst, traits });
    builder->addAliasResource(src, dst);
}

constexpr VkFormat toVkFormat(ImageFormat const &format) noexcept;

inline constexpr VkViewport getViewport(Camera3D const &camera) {
    return {
        .x = static_cast<float>(camera.viewport.offset.x),
        .y = static_cast<float>(camera.viewport.offset.y),
        .width = static_cast<float>(camera.viewport.extent.x),
        .height = static_cast<float>(camera.viewport.extent.y),
        .minDepth = 0.0f,
        .maxDepth = 1.0f,
    };
}
inline constexpr VkRect2D getScissor(Camera3D const &camera) {
    return {
        .offset = { 
            .x = static_cast<int32_t>(camera.scissor.offset.x),
            .y = static_cast<int32_t>(camera.scissor.offset.y),
        },
        .extent{ 
            .width = camera.scissor.extent.x,
            .height = camera.scissor.extent.y,
        },
    };
}

inline constexpr VkFormat getImageFormat(Entity image, VkFormat fallback = MAIN_IMAGE_INFO.imageInfo.format) {
    if(image.valid()) {
        if(image.contains<vk::Image>()) {
            if(image.contains<vk::Image>())
                return image.get<vk::Image>().createInfo.image.format;
            if(image.contains<vk::ImageCreateInfo>()) 
                return image.get<vk::ImageCreateInfo>().image.format;
        }
    }

    return fallback;
}

}
