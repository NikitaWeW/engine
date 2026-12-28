#include "engine/renderer/UiRenderer.hpp"
#include "engine/renderer/RenderUtils.hpp"
#include "engine/renderer/ResourceManager.hpp"
#include "clay.h"
#include "engine/renderer/SceneRenderer.hpp"
#include "engine/scene/Scene.hpp"

constexpr static Clay_ElementId getId(egn::Entity e) {
    return { .id = static_cast<uint32_t>(e.unique()),
        .stringId = {
            .isStaticallyAllocated = false,
            .length = static_cast<int32_t>(e.name().length()),
            .chars = e.name().data(),
        }, };
}

constexpr static Clay_SizingAxis getSizingAxis(egn::ui::Layout::SizingAxis const &axis) {
    Clay_SizingAxis res;
    switch(axis.type) {
        default:
        case egn::ui::Layout::SizingAxis::Type::Fit:
            res.type = CLAY__SIZING_TYPE_FIT;
            res.size.minMax.min = axis.size.min;
            res.size.minMax.max = axis.size.max;
            break;
        case egn::ui::Layout::SizingAxis::Type::Grow:
            res.type = CLAY__SIZING_TYPE_GROW;
            res.size.minMax.min = axis.size.min;
            res.size.minMax.max = axis.size.max;
            break;
        case egn::ui::Layout::SizingAxis::Type::Percent:
            res.type = CLAY__SIZING_TYPE_PERCENT;
            res.size.percent = axis.size.percent;
            break;
        case egn::ui::Layout::SizingAxis::Type::Fixed:
            res.type = CLAY__SIZING_TYPE_FIXED;
            res.size.minMax.min = axis.size.min;
            res.size.minMax.max = axis.size.max;
            break;
    }

    return res;
}
constexpr static Clay_LayoutAlignmentX getAlignment(egn::ui::Layout::ChildAlignment::X const &a) {
    switch(a) {
        default:
        case egn::ui::Layout::ChildAlignment::X::Left: return CLAY_ALIGN_X_LEFT;
        case egn::ui::Layout::ChildAlignment::X::Right: return CLAY_ALIGN_X_RIGHT;
        case egn::ui::Layout::ChildAlignment::X::Center: return CLAY_ALIGN_X_CENTER;
    }
}
constexpr static Clay_LayoutAlignmentY getAlignment(egn::ui::Layout::ChildAlignment::Y const &a) {
    switch(a) {
        default:
        case egn::ui::Layout::ChildAlignment::Y::Top: return CLAY_ALIGN_Y_TOP;
        case egn::ui::Layout::ChildAlignment::Y::Bottom: return CLAY_ALIGN_Y_BOTTOM;
        case egn::ui::Layout::ChildAlignment::Y::Center: return CLAY_ALIGN_Y_CENTER;
    }
}
constexpr static Clay_LayoutDirection getLayoutDirection(egn::ui::Layout::Direction const &direction) {
    switch(direction) {
        default:
        case egn::ui::Layout::Direction::LeftToRight: return CLAY_LEFT_TO_RIGHT;
        case egn::ui::Layout::Direction::TopToBottom: return CLAY_TOP_TO_BOTTOM;
    }
}
constexpr static Clay_LayoutConfig getLayout(egn::ui::Layout const &layout) {
    Clay_LayoutConfig res;
    res.sizing.width = getSizingAxis(layout.sizing.width);
    res.sizing.height = getSizingAxis(layout.sizing.height);
    res.padding = {
        .left = layout.padding.left,
        .right = layout.padding.right,
        .top = layout.padding.top,
        .bottom = layout.padding.bottom,
    };
    res.childGap = layout.childGap;
    res.childAlignment.x = getAlignment(layout.childAlignment.x);
    res.childAlignment.y = getAlignment(layout.childAlignment.y);
    res.layoutDirection = getLayoutDirection(layout.direction);

    return res;
}
static Clay_FloatingAttachPointType getAttachPoints(egn::ui::FloatingElement::AttachPoints::Type const &points) {
    switch(points) {
        default:
        case egn::ui::FloatingElement::AttachPoints::Type::LeftTop: return CLAY_ATTACH_POINT_LEFT_TOP;
        case egn::ui::FloatingElement::AttachPoints::Type::LeftCenter: return CLAY_ATTACH_POINT_LEFT_CENTER;
        case egn::ui::FloatingElement::AttachPoints::Type::LeftBottom: return CLAY_ATTACH_POINT_LEFT_BOTTOM;
        case egn::ui::FloatingElement::AttachPoints::Type::CenterTop: return CLAY_ATTACH_POINT_CENTER_TOP;
        case egn::ui::FloatingElement::AttachPoints::Type::CenterCenter: return CLAY_ATTACH_POINT_CENTER_CENTER;
        case egn::ui::FloatingElement::AttachPoints::Type::CenterBottom: return CLAY_ATTACH_POINT_CENTER_BOTTOM;
        case egn::ui::FloatingElement::AttachPoints::Type::RightTop: return CLAY_ATTACH_POINT_RIGHT_TOP;
        case egn::ui::FloatingElement::AttachPoints::Type::RightCenter: return CLAY_ATTACH_POINT_RIGHT_CENTER;
        case egn::ui::FloatingElement::AttachPoints::Type::RightBottom: return CLAY_ATTACH_POINT_RIGHT_BOTTOM;
    }
}
static Clay_PointerCaptureMode getPointerMode(egn::ui::FloatingElement::PointerCaptureMode const &mode) {
    switch(mode) {
        default:
        case egn::ui::FloatingElement::PointerCaptureMode::Capture: return CLAY_POINTER_CAPTURE_MODE_CAPTURE;
        case egn::ui::FloatingElement::PointerCaptureMode::Passthrough: return CLAY_POINTER_CAPTURE_MODE_PASSTHROUGH;
        case egn::ui::FloatingElement::PointerCaptureMode::Parent:
            LOG_WARN("egn::ui::FloatingElement::PointerCaptureMode::Parent not supported!");
            return CLAY_POINTER_CAPTURE_MODE_PASSTHROUGH;
    }
}
static Clay_FloatingAttachToElement getAttachTo(egn::ui::FloatingElement::AttachToElement const &to) {
    switch(to) {
        default:
        case egn::ui::FloatingElement::AttachToElement::None: return CLAY_ATTACH_TO_NONE;
        case egn::ui::FloatingElement::AttachToElement::Parent: return CLAY_ATTACH_TO_PARENT;
        case egn::ui::FloatingElement::AttachToElement::ElementWithId: return CLAY_ATTACH_TO_ELEMENT_WITH_ID;
        case egn::ui::FloatingElement::AttachToElement::Root: return CLAY_ATTACH_TO_ROOT;
    }
}
static Clay_FloatingClipToElement getFloatingClip(egn::ui::FloatingElement::ClipToElement const &to) {
    switch(to) {
        default:
        case egn::ui::FloatingElement::ClipToElement::None: return CLAY_CLIP_TO_NONE;
        case egn::ui::FloatingElement::ClipToElement::AttachedParent: return CLAY_CLIP_TO_ATTACHED_PARENT;
    }
}
static Clay_FloatingElementConfig getFloating(egn::ui::FloatingElement const &floating) {
    Clay_FloatingElementConfig res;
    res.offset.x = floating.offset.x;
    res.offset.y = floating.offset.y;

    res.expand.width = floating.expand.x;
    res.expand.height = floating.expand.y;

    res.parentId = getId(floating.parent).id;

    res.zIndex = floating.zIndex;

    res.attachPoints.element = getAttachPoints(floating.attachPoints.element);
    res.attachPoints.parent = getAttachPoints(floating.attachPoints.parent);

    res.pointerCaptureMode = getPointerMode(floating.pointerCaptureMode);

    res.attachTo = getAttachTo(floating.attachTo);

    res.clipTo = getFloatingClip(floating.clipTo);

    return res;
}
static Clay_Color getColor(glm::vec4 const &color) {
    return {
        .r = color.r,
        .g = color.g,
        .b = color.b,
        .a = color.a,
    };
}
static Clay_ClipElementConfig getClip(egn::ui::ClipElement const &clip) {
    return {
        .horizontal = clip.horizontal,
        .vertical = clip.vertical,
        .childOffset = { clip.childOffset.x, clip.childOffset.y },
    };
}
static Clay_BorderElementConfig getBorder(egn::ui::Border const &border) {
    return {
        .color = {
            .r = border.color.r,
            .g = border.color.g,
            .b = border.color.b,
            .a = border.color.a,
        },
        .width = {
            .left = border.size.left,
            .right = border.size.right,
            .top = border.size.top,
            .bottom = border.size.bottom,
            .betweenChildren = border.size.betweenChildren,
        },
    };
}

struct ImageData {
    std::unique_ptr<egn::ui::Image> data;
};
static Clay_ElementDeclaration getElement(egn::Entity e) {
    Clay_ElementDeclaration res = {};

    if(e.contains<egn::ui::Layout>()) {
        res.layout = getLayout(e.get<egn::ui::Layout>());
    }
    if(e.contains<egn::ui::FloatingElement>()) {
        res.floating = getFloating(e.get<egn::ui::FloatingElement>());
    }
    if(e.contains<egn::ui::BackgroundColor>()) {
        res.backgroundColor = getColor(e.get<egn::ui::BackgroundColor>().color);
    }
    if(e.contains<egn::ui::OverlayColor>()) {
        res.overlayColor = getColor(e.get<egn::ui::OverlayColor>().color);
    }
    if(e.contains<egn::ui::ClipElement>()) {
        res.clip = getClip(e.get<egn::ui::ClipElement>());
    }
    if(e.contains<egn::ui::CornerRadius>()) {
        auto const &corner = e.get<egn::ui::CornerRadius>();
        res.cornerRadius = {
            .topLeft = corner.topLeft,
            .topRight = corner.topRight,
            .bottomLeft = corner.bottomLeft,
            .bottomRight = corner.bottomRight,
        };
    }
    if(e.contains<egn::ui::Image>()) {
        auto &data = e.try_emplace<ImageData>(std::make_unique<egn::ui::Image>()).data;
        auto const &image = e.get<egn::ui::Image>();
        if(!image.image.contains<egn::Image>() || !image.image.contains<egn::vk::Image>()) {
            LOG_ERROR("Invalid egn::ui::Image!");
        }
        *data = image;
        res.image.imageData = data.get();
    }
    if(e.contains<egn::ui::Transition>()) {
        assert(false && "not implemented D:");
    }
    if(e.contains<egn::ui::CustomElement>()) {
        res.custom.customData = &e.get<egn::ui::CustomElement>();
    }
    if(e.contains<egn::ui::Border>()) {
        res.border = getBorder(e.get<egn::ui::Border>());
    }

    return res;
}
static void processElement(egn::Entity e) {
    Clay__OpenElementWithId(getId(e));
    Clay__ConfigureOpenElement(getElement(e));

    if(e.contains<egn::ui::Text>()) {
        assert(false && "not implemented D:");
        // Clay__OpenTextElement();
    }

    for(auto i = e.child(); i.valid(); i = i.next()) {
        if(e.contains<egn::ui::Element>()) {
            processElement(i);
        }
    }

    Clay__CloseElement();
}

struct RectInstance {
    glm::vec2 pos;
    glm::vec2 size;
    glm::vec4 color;
    int32_t textureIndex = -1;
    float radiusTL, radiusTR; // Corner rounding
    float radiusBL, radiusBR; //
    float borderL, borderR; // Border widths
    float borderT, borderB; //
};
struct RenderData {
    std::vector<RectInstance> instances;
    egn::Entity target;
    egn::Entity quadPipeline;
};

static void draw(VkCommandBuffer cb, Clay_RenderCommand const &cmd, RenderData &data, bool flush, egn::PassData const &passData) {
    auto const &dimensions = data.target.get<egn::vk::Image>().createInfo.image.dimensions;

    Clay_BoundingBox boundingBox = (Clay_BoundingBox) {
        .x = std::roundf(cmd.boundingBox.x),
        .y = std::roundf(cmd.boundingBox.y),
        .width = std::roundf(cmd.boundingBox.width),
        .height = std::roundf(cmd.boundingBox.height),
    };

    bool scissorChanged = false;
    switch(cmd.commandType) {
        case CLAY_RENDER_COMMAND_TYPE_TEXT: {
            assert(false && "TODO");
            break;
        }
        case CLAY_RENDER_COMMAND_TYPE_RECTANGLE:
        case CLAY_RENDER_COMMAND_TYPE_IMAGE: {
            Clay_RectangleRenderData const &config = cmd.renderData.rectangle;
            Clay_Color c = config.backgroundColor;

            bool isImage = cmd.commandType == CLAY_RENDER_COMMAND_TYPE_IMAGE;

            RectInstance &dst = data.instances.emplace_back();
            dst.pos.x = boundingBox.x;
            dst.pos.y = boundingBox.y;
            dst.size.x = boundingBox.width;
            dst.size.y = boundingBox.height;

            dst.pos = dst.pos / glm::vec2(dimensions.width, dimensions.height) * 2.0f - 1.0f;
            dst.size = dst.size / glm::vec2(dimensions.width, dimensions.height) * 2.0f;

            if(isImage) {
                auto const &imageInfo = static_cast<egn::ui::Image *>(cmd.renderData.image.imageData);
                auto index = imageInfo->image.get<egn::ResourceAllocator::ImageIndex>().index;
                // auto const &image = imageInfo->image.get<egn::vk::Image>();
                dst.textureIndex = index;
            } else {
                dst.textureIndex = -1; // This means no image, use albedo color
            }

            // colour
            dst.color.r = c.r;
            dst.color.g = c.g;
            dst.color.b = c.b;
            dst.color.a = c.a;

            // corner radii
            Clay_CornerRadius r = config.cornerRadius;
            dst.radiusTL = r.topLeft;
            dst.radiusTR = r.topRight;
            dst.radiusBL = r.bottomLeft;
            dst.radiusBR = r.bottomRight;

            dst.borderT = 0.0f;
            dst.borderR = 0.0f;
            dst.borderB = 0.0f;
            dst.borderL = 0.0f;

            break;
        }
        case CLAY_RENDER_COMMAND_TYPE_SCISSOR_START: {
            scissorChanged = true;
            break;
        }
        case CLAY_RENDER_COMMAND_TYPE_SCISSOR_END: {
            scissorChanged = true;
            break;
        }
        case CLAY_RENDER_COMMAND_TYPE_BORDER: {
            Clay_BorderRenderData const &br = cmd.renderData.border;

            float rf = br.color.r / 255.0f;
            float gf = br.color.g / 255.0f;
            float bf = br.color.b / 255.0f;
            float af = br.color.a / 255.0f;

            float x = boundingBox.x;
            float y = boundingBox.y;
            float w = boundingBox.width;
            float h = boundingBox.height;

            float top = br.width.top;
            float bottom = br.width.bottom;
            float left = br.width.left;
            float right = br.width.right;

            RectInstance &dst = data.instances.emplace_back();

            dst.pos.x = x - left;
            dst.pos.y = y - top;
            dst.size.x = w + right;
            dst.size.y = h + bottom;

            dst.borderB = bottom;
            dst.borderL = left;
            dst.borderT = top;
            dst.borderR = right;

            // Clay borders are inset, but adding support to outset borders
            // Is as easy as this + some minor changes in shader too
            constexpr bool CLAY_BORDERS_ARE_INSET = true;
            if(CLAY_BORDERS_ARE_INSET) {
                // Normal behaviour
                dst.pos.x = x;
                dst.pos.y = y;
                dst.size.x = w;
                dst.size.y = h;
            } else {
                // Hypothetical behaviour, if the borders were outside
                dst.pos.x = x - left;
                dst.pos.y = y - top;
                dst.size.x = w + left + right;
                dst.size.y = h + top + bottom;
            }

            dst.pos = dst.pos / glm::vec2(dimensions.width, dimensions.height) * 2.0f - 1.0f;
            dst.size = dst.size / glm::vec2(dimensions.width, dimensions.height) * 2.0f;

            dst.color.r = rf;
            dst.color.g = gf;
            dst.color.b = bf;
            dst.color.a = af;

            dst.radiusTL = br.cornerRadius.topLeft;
            dst.radiusTR = br.cornerRadius.topRight;
            dst.radiusBR = br.cornerRadius.bottomRight;
            dst.radiusBL = br.cornerRadius.bottomLeft;

            dst.textureIndex = -1;

            break;
        }

        case CLAY_RENDER_COMMAND_TYPE_CUSTOM: {
            LOG_ERROR("Unhandled custom ui render command");
            return;
        }
        default: {
            LOG_ERROR("Unhandled ui render command");
            return;
        }
    }

    // Flush draw calls if scissors about to change in this iteration
    if(flush || scissorChanged) {
        scissorChanged = false;
        // Render Rectangles and Images
        if(data.instances.size() > 0) {
            auto const &pipeline = data.quadPipeline.get<egn::vk::Pipeline>();
            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline.pipeline);
            egn::vk::bindDescriptorSet(cb, pipeline, 0);

            struct PushConstants {
                VkDeviceAddress instances;
            } pushConstants;
            pushConstants.instances = egn::pushUniform(*passData.uniformBuffer, data.instances, 0, 16);

            vkCmdPushConstants(cb,
                pipeline.layout.layout,
                VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
                0,
                sizeof(pushConstants),
                &pushConstants);

            vkCmdDrawIndexed(cb, 4, data.instances.size(), 0, 0, 0);
        }

        // Clear instance arrays, as they were flushed to their render calls
        data.instances.clear();

        // Text rendering
        // if(renderer.glyphVtxArray.count > 0) {
        // glUseProgram(renderer.textShader);

        // glActiveTexture(GL_TEXTURE0);
        // glBindTexture(GL_TEXTURE_2D, renderer.fontTextures[0]);

        // glActiveTexture(GL_TEXTURE1);
        // glBindTexture(GL_TEXTURE_2D, renderer.fontTextures[1]);

        // glActiveTexture(GL_TEXTURE2);
        // glBindTexture(GL_TEXTURE_2D, renderer.fontTextures[2]);

        // glActiveTexture(GL_TEXTURE3);
        // glBindTexture(GL_TEXTURE_2D, renderer.fontTextures[3]);

        // GLint uScreenLoc = glGetUniformLocation(renderer.textShader, "uScreen");
        // glUniform2f(uScreenLoc, renderer.screenWidth, renderer.screenHeight);

        // glBindVertexArray(renderer.textVAO);
        // glBindBuffer(GL_ARRAY_BUFFER, renderer.textVBO);

        // glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(struct GlyphVtx) * 6 * gVerts.count, renderer.glyphVtxArray.instData);

        // glDrawArrays(GL_TRIANGLES, 0, renderer.glyphVtxArray.count * 6);

        // glBindVertexArray(0);
        // glBindTexture(GL_TEXTURE_2D, 0);
        // }
        // renderer.glyphVtxArray.count = 0;

        if(cmd.commandType == CLAY_RENDER_COMMAND_TYPE_SCISSOR_START) {
            VkRect2D scissor{
                .offset = {
                    .x = static_cast<int32_t>(dimensions.width - (cmd.boundingBox.x + cmd.boundingBox.width)),
                    .y = static_cast<int32_t>(dimensions.height - (cmd.boundingBox.y + cmd.boundingBox.height)),
                },
                .extent = {
                    .width = static_cast<uint32_t>(cmd.boundingBox.width),
                    .height = static_cast<uint32_t>(cmd.boundingBox.height),
                },
            };
            vkCmdSetScissor(cb, 0, 1, &scissor);
        } else {
            VkRect2D scissor{
                .offset = { 0, 0 },
                .extent{ dimensions.width, dimensions.height },
            };
            vkCmdSetScissor(cb, 0, 1, &scissor);
        }
    }
}
static void draw(VkCommandBuffer cb, Clay_RenderCommandArray const &ca, RenderData &data, egn::PassData const &passData) {
    assert(data.instances.empty());
    auto const &dimensions = data.target.get<egn::vk::Image>().createInfo.image.dimensions;
    VkViewport vp{
        .x = 0.0f,
        .y = 0.0f,
        .width = static_cast<float>(dimensions.width),
        .height = static_cast<float>(dimensions.height),
        .minDepth = 0.0f,
        .maxDepth = 1.0f,
    };
    vkCmdSetViewport(cb, 0, 1, &vp);

    VkRenderingAttachmentInfo colorAttachment{
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = data.target.get<egn::vk::Image>().view,
        .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        .loadOp = VK_ATTACHMENT_LOAD_OP_LOAD,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .clearValue{ .color{
            { 0.0f, 0.0f, 0.0f, 0.0f },
        } },
    };

    VkRenderingInfo renderingInfo{
        .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
        .renderArea = {
            .offset = {0, 0},
            .extent = {dimensions.width, dimensions.height},
        },
        .layerCount = 1,
        .colorAttachmentCount = 1,
        .pColorAttachments = &colorAttachment,
        .pDepthAttachment = nullptr,
    };
    vkCmdBeginRendering(cb, &renderingInfo);
    for(int i = 0; i < ca.length; i++) {
        Clay_RenderCommand const &cmd = ca.internalArray[i];
        draw(cb, cmd, data, i == ca.length - 1, passData);
    }
    vkCmdEndRendering(cb);
}
static constexpr std::string_view getClayErrorString(Clay_ErrorType type) {
    switch(type) {
        case CLAY_ERROR_TYPE_TEXT_MEASUREMENT_FUNCTION_NOT_PROVIDED: return "TEXT_MEASUREMENT_FUNCTION_NOT_PROVIDED";
        case CLAY_ERROR_TYPE_ARENA_CAPACITY_EXCEEDED: return "ARENA_CAPACITY_EXCEEDED";
        case CLAY_ERROR_TYPE_ELEMENTS_CAPACITY_EXCEEDED: return "ELEMENTS_CAPACITY_EXCEEDED";
        case CLAY_ERROR_TYPE_TEXT_MEASUREMENT_CAPACITY_EXCEEDED: return "TEXT_MEASUREMENT_CAPACITY_EXCEEDED";
        case CLAY_ERROR_TYPE_DUPLICATE_ID: return "DUPLICATE_ID";
        case CLAY_ERROR_TYPE_FLOATING_CONTAINER_PARENT_NOT_FOUND: return "FLOATING_CONTAINER_PARENT_NOT_FOUND";
        case CLAY_ERROR_TYPE_PERCENTAGE_OVER_1: return "PERCENTAGE_OVER_1";
        case CLAY_ERROR_TYPE_INTERNAL_ERROR: return "INTERNAL_ERROR";
        case CLAY_ERROR_TYPE_UNBALANCED_OPEN_CLOSE: return "UNBALANCED_OPEN_CLOSE";
        case CLAY_ERROR_TYPE_HASH_MAP_CAPACITY_EXCEEDED: return "HASH_MAP_CAPACITY_EXCEEDED";
        default: return "UNKNOWN";
    }
}
static void handleClayError(Clay_ErrorData errorData) {
    LOG_ERROR("Clay {} error: {}", getClayErrorString(errorData.errorType), errorData.errorText.chars);
}

void egn::addUiRenderPass(rg::RenderGraphBuilder &builder, std::string const &dst, std::string const &name) {
    static bool isClayInitialized = false;

    if(!isClayInitialized) {
        // Note: malloc is only used here as an example, any allocator that provides
        // a pointer to addressable memory of at least totalMemorySize will work
        uint64_t totalMemorySize = Clay_MinMemorySize();
        Clay_Arena arena = Clay_CreateArenaWithCapacityAndMemory(totalMemorySize, malloc(totalMemorySize));

        // Note: screenWidth and screenHeight will need to come from your environment, Clay doesn't handle window related tasks
        Clay_Initialize(arena, (Clay_Dimensions) { }, (Clay_ErrorHandler) { handleClayError });

        isClayInitialized = true;
    }

    builder.addPass(rg::makePass<RenderData>(
        name,
        VK_QUEUE_GRAPHICS_BIT,
        [&](rg::RenderPassBuilder &builder, void *) {
            auto target = builder->getAliasResources().contains(dst) ? builder->getAliasResources().at(dst) : dst;
            builder->addAliasResource("ui_target", target);
            builder.addResourceWrite({ "ui_target", COLOR_ATTACHMENT_TRAITS });
            builder->addAliasResource(dst, "ui_target");
        },
        [&](rg::RenderGraph const &result, RenderData &passData, void *pRenderer) {
            PassData &renderer = *static_cast<PassData *>(pRenderer);
            passData.target = result.getResource("ui_target");
            if(!passData.quadPipeline.valid()) {
                passData.quadPipeline = makePipeline(*renderer.registry, renderer.device->device, "ui/rect.glsl", {
                    .dynamicState = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR},
                    .input = {
                        .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_FAN,
                    },
                    .attachments = {
                        .color = {getImageFormat(passData.target, egn::MAIN_IMAGE_INFO.imageInfo.format)},
                    },
                    .depthStencil = {
                    },
                    .rasterization = {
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
            assert(passData.quadPipeline.valid());
            passData.instances.reserve(4098);
        },
        [&, name](VkCommandBuffer cb, RenderData &passData, void *pRenderer) {
            PassData &renderer = *static_cast<PassData *>(pRenderer);

            auto targets = renderer.registry->view<ui::Target>();
            auto it = std::ranges::find_if(targets.begin(), targets.end(), [&](auto const &e) { return e.template get<ui::Target>().name == name; });
            if(it != targets.end()) {
                auto const &dimensions = passData.target.get<vk::Image>().createInfo.image.dimensions;
                Clay_SetLayoutDimensions(Clay_Dimensions{ static_cast<float>(dimensions.width), static_cast<float>(dimensions.height) });
                Clay_SetPointerState(Clay_Vector2{ 0, 0 }, false);
                Clay_UpdateScrollContainers(true, (Clay_Vector2) { 0, 0 }, renderer.deltatime);

                Clay_BeginLayout();

                for(auto e : targets) {
                    processElement(e);
                }
                Clay_RenderCommandArray ca = Clay_EndLayout(renderer.deltatime);

                draw(cb, ca, passData, renderer);
            } else {
                LOG_WARN("Ui renderer {} has no target! {}", name, targets);
            }
        }
    ));
}
