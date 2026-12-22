#include "engine/renderer/UiRenderer.hpp"
#include "clay.h"
#include "engine/scene/Scene.hpp"

constexpr static Clay_ElementId getId(egn::Entity e) {
    return { .id = static_cast<uint32_t>(e.unique()),
        .stringId = {
            .isStaticallyAllocated = false,
            .length = static_cast<int32_t>(e.name().length()),
            .chars = e.name().data(),
        } };
}

constexpr static Clay_SizingAxis getSizingAxis(egn::ui::Layout::SizingAxis const &axis) {
    Clay_SizingAxis res;
    switch(axis.type) {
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
        case egn::ui::Layout::ChildAlignment::X::Left: return CLAY_ALIGN_X_LEFT;
        case egn::ui::Layout::ChildAlignment::X::Right: return CLAY_ALIGN_X_RIGHT;
        case egn::ui::Layout::ChildAlignment::X::Center: return CLAY_ALIGN_X_CENTER;
    }
}
constexpr static Clay_LayoutAlignmentY getAlignment(egn::ui::Layout::ChildAlignment::Y const &a) {
    switch(a) {
        case egn::ui::Layout::ChildAlignment::Y::Top: return CLAY_ALIGN_Y_TOP;
        case egn::ui::Layout::ChildAlignment::Y::Bottom: return CLAY_ALIGN_Y_BOTTOM;
        case egn::ui::Layout::ChildAlignment::Y::Center: return CLAY_ALIGN_Y_CENTER;
    }
}
constexpr static Clay_LayoutDirection getLayoutDirection(egn::ui::Layout::Direction const &direction) {
    switch(direction) {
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
    res.layoutDirection = getLayoutDirection(layout.layoutDirection);

    return res;
}
static Clay_FloatingAttachPointType getAttachPoints(egn::ui::FloatingElement::AttachPoints::Type const &points) {
    switch(points) {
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
        case egn::ui::FloatingElement::PointerCaptureMode::Capture: return CLAY_POINTER_CAPTURE_MODE_CAPTURE;
        case egn::ui::FloatingElement::PointerCaptureMode::Passthrough: return CLAY_POINTER_CAPTURE_MODE_PASSTHROUGH;
        case egn::ui::FloatingElement::PointerCaptureMode::Parent:
            LOG_WARN("egn::ui::FloatingElement::PointerCaptureMode::Parent not supported!");
            return CLAY_POINTER_CAPTURE_MODE_PASSTHROUGH;
    }
}
static Clay_FloatingAttachToElement getAttachTo(egn::ui::FloatingElement::AttachToElement const &to) {
    switch(to) {
        case egn::ui::FloatingElement::AttachToElement::None: return CLAY_ATTACH_TO_NONE;
        case egn::ui::FloatingElement::AttachToElement::Parent: return CLAY_ATTACH_TO_PARENT;
        case egn::ui::FloatingElement::AttachToElement::ElementWithId: return CLAY_ATTACH_TO_ELEMENT_WITH_ID;
        case egn::ui::FloatingElement::AttachToElement::Root: return CLAY_ATTACH_TO_ROOT;
    }
}
static Clay_FloatingClipToElement getFloatingClip(egn::ui::FloatingElement::ClipToElement const &to) {
    switch(to) {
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

struct ImageData {
    std::unique_ptr<egn::Entity> dumb;
};
static Clay_ElementDeclaration getElement(egn::Entity e) {
    Clay_ElementDeclaration res;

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
        auto &data = e.try_emplace<ImageData>(std::make_unique<egn::Entity>()).dumb;
        auto const &image = e.get<egn::ui::Image>().image;
        if(!image.contains<egn::Image>()) {
            LOG_ERROR("Invalid egn::ui::Image!");
        }
        *data = image;
        res.image.imageData = data.get();
    }

    return res;
}
static void processElement(egn::Entity e) {
    Clay__OpenElementWithId(getId(e));
    Clay__ConfigureOpenElement(getElement(e));
    // Clay__OpenTextElement();

    for(auto e : e.children()) {
        if(e.contains<egn::ui::Element>()) {
            processElement(e);
        }
    }

    Clay__CloseElement();
}

void egn::UiRenderer::setRoot(Entity e) {
    mRoot = e;
}
void egn::UiRenderer::preFrame(RestrictedEntity<vk::Image> target, uint, float dt) {
    assert(mRoot.valid());
    mTarget = target;
    mDeltatime = dt;
}

struct RectInstance {
    float x, y, w, h; // Draw where on screen
    float u, v; // Image region
    float r, g, b, a; // Color
    float radiusTL, radiusTR; // Corner rounding
    float radiusBL, radiusBR; //
    float borderL, borderR; // Border widths
    float borderT, borderB; //
    int32_t textureIndex;
    float pad[3];
};
struct UiRendererRenderData {
    std::vector<RectInstance> instances;
    egn::Entity target;
    egn::Entity quadPipeline;
    egn::CommandBuffers *cb;
    Clay_RenderCommandArray *ca;
};

static void draw(Clay_RenderCommand const &cmd, UiRendererRenderData &data) {
    Clay_BoundingBox boundingBox = (Clay_BoundingBox) {
        .x = roundf(cmd.boundingBox.x),
        .y = roundf(cmd.boundingBox.y),
        .width = roundf(cmd.boundingBox.width),
        .height = roundf(cmd.boundingBox.height),
    };

    bool scissorChanged = false;
    switch(cmd.commandType) {
        case CLAY_RENDER_COMMAND_TYPE_TEXT: {
            // renderer.renderTextFunction(cmd, &renderer.glyphVtxArray, userData);
            assert(false && "TODO");
            break;
        }
        case CLAY_RENDER_COMMAND_TYPE_RECTANGLE:
        case CLAY_RENDER_COMMAND_TYPE_IMAGE: {
            Clay_RectangleRenderData const &config = cmd.renderData.rectangle;
            Clay_Color c = config.backgroundColor;

            bool isImage = cmd.commandType == CLAY_RENDER_COMMAND_TYPE_IMAGE;

            RectInstance &dst = data.instances.emplace_back();
            dst.x = boundingBox.x;
            dst.y = boundingBox.y;
            dst.w = boundingBox.width;
            dst.h = boundingBox.height;

            if(isImage) {
                auto const &image = static_cast<egn::Entity *>(cmd.renderData.image.imageData)->get<egn::vk::Image>();
                dst.u0 = 0;
                dst.u1 = 0;
                dst.v0 = image.createInfo.image.dimensions.width;
                dst.v1 = image.createInfo.image.dimensions.height;
                dst.texToUse = (float) imgConf.textureToUse;
            } else {
                dst.u0 = dst.v0 = 0.0f;
                dst.u1 = dst.v1 = 1.0f;
                dst.textureIndex = -1; // This means no image, use albedo color
            }

            // colour
            dst.r = rf;
            dst.g = gf;
            dst.b = bf;
            dst.a = af;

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

            quads.count++;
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
            Clay_BorderRenderData *br = &cmd.renderData.border;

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

            int idx = quads.count;
            RectInstance *dst = &quads.instData[idx];

            dst.x = x - left;
            dst.y = y - top;
            dst.w = w + right;
            dst.h = h + bottom;

            dst.borderB = bottom;
            dst.borderL = left;
            dst.borderT = top;
            dst.borderR = right;

            // Clay borders are inset, but adding support to outset borders
            // Is as easy as this + some minor changes in shader too
            bool CLAY_BORDERS_ARE_INSET = true;
            if(CLAY_BORDERS_ARE_INSET) {
                // Normal behaviour
                dst.x = x;
                dst.y = y;
                dst.w = w;
                dst.h = h;
            } else {
                // Hypotethical behaviour, if the borders were outside
                dst.x = x - left;
                dst.y = y - top;
                dst.w = w + left + right;
                dst.h = h + top + bottom;
            }

            dst.u0 = 0.0f;
            dst.v0 = 0.0f;
            dst.u1 = 1.0f;
            dst.v1 = 1.0f;

            dst.r = rf;
            dst.g = gf;
            dst.b = bf;
            dst.a = af;

            dst.radiusTL = br.cornerRadius.topLeft;
            dst.radiusTR = br.cornerRadius.topRight;
            dst.radiusBR = br.cornerRadius.bottomRight;
            dst.radiusBL = br.cornerRadius.bottomLeft;

            dst.texToUse = -1.0f;

            quads.count++;
            break;
        }

        case CLAY_RENDER_COMMAND_TYPE_CUSTOM: {
            // printf("Unhandled clay cmd: custom\n");
            break;
        }
        default: {
            printf("Error: unhandled render command\n");
            exit(1);
        }
    }

    // Flush draw calls if scissors about to change in this iteration
    if(i == cmds.length - 1 || scissorChanged) {
        scissorChanged = false;
        // Render Recatangles and Images
        if(quads.count > 0) {
            glUseProgram(renderer.quadShaderId);

            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, renderer.imageTextures[0]);
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, renderer.imageTextures[1]);
            glActiveTexture(GL_TEXTURE2);
            glBindTexture(GL_TEXTURE_2D, renderer.imageTextures[2]);
            glActiveTexture(GL_TEXTURE3);
            glBindTexture(GL_TEXTURE_2D, renderer.imageTextures[3]);

            // set uniforms
            GLint locScreen = glGetUniformLocation(renderer.quadShaderId, "uScreen");
            glUniform2f(locScreen, (float) renderer.screenWidth, (float) renderer.screenHeight);

            glBindVertexArray(renderer.quadVAO);

            // upload all instances at once
            glBindBuffer(GL_ARRAY_BUFFER, renderer.quadInstanceVBO);

            // rectangles are solid colour — disable atlas use
            glBufferSubData(GL_ARRAY_BUFFER, 0, quads.count * sizeof(RectInstance), quads.instData);

            // draw unit quad (4 verts) instanced
            glDrawArraysInstanced(GL_TRIANGLE_FAN, 0, 4, quads.count);
            renderer.totalDrawCallsToOpenGl += 1;

            glBindVertexArray(0);
            glUseProgram(0);
        }
        // Clrear instance arrays, as they were flushed to their render calls
        quads.count = 0;

        // Text rendering
        if(renderer.glyphVtxArray.count > 0) {
            glUseProgram(renderer.textShader);

            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, renderer.fontTextures[0]);

            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, renderer.fontTextures[1]);

            glActiveTexture(GL_TEXTURE2);
            glBindTexture(GL_TEXTURE_2D, renderer.fontTextures[2]);

            glActiveTexture(GL_TEXTURE3);
            glBindTexture(GL_TEXTURE_2D, renderer.fontTextures[3]);

            GLint uScreenLoc = glGetUniformLocation(renderer.textShader, "uScreen");
            glUniform2f(uScreenLoc, renderer.screenWidth, renderer.screenHeight);

            glBindVertexArray(renderer.textVAO);
            glBindBuffer(GL_ARRAY_BUFFER, renderer.textVBO);

            glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(struct GlyphVtx) * 6 * gVerts.count, renderer.glyphVtxArray.instData);

            glDrawArrays(GL_TRIANGLES, 0, renderer.glyphVtxArray.count * 6);
            renderer.totalDrawCallsToOpenGl += 1;

            glBindVertexArray(0);
            glBindTexture(GL_TEXTURE_2D, 0);
        }
        renderer.glyphVtxArray.count = 0;

        if(cmd.commandType == CLAY_RENDER_COMMAND_TYPE_SCISSOR_START) {
            Clay_BoundingBox bb = cmd.boundingBox;
            GLint x = (GLint) bb.x;
            GLint y = (GLint) (renderer.screenHeight - (bb.y + bb.height));
            GLsizei w = (GLsizei) bb.width;
            GLsizei h = (GLsizei) bb.height;

            glEnable(GL_SCISSOR_TEST);
            glScissor(x, y, w, h);
        } else {
            glDisable(GL_SCISSOR_TEST);
        }
    }
}
static void draw(UiRendererRenderData &data) {
    data.instances.clear();
    for(int i = 0; i < data.ca->length; i++) {
        Clay_RenderCommand const &cmd = data.ca->internalArray[i];
        draw(cmd, data);
    }
}

egn::UiRenderer::UiRenderer(egn::vk::Device const &device) {
    mRenderData = new UiRendererRenderData;
}
egn::UiRenderer::~UiRenderer() {
    if(mRenderData) {
        delete mRenderData;
    }
}

void egn::UiRenderer::render(CommandBuffers &commandBuffers) {
    auto const &dimensions = mTarget.get<vk::Image>().createInfo.image.dimensions;
    Clay_SetLayoutDimensions(Clay_Dimensions{ static_cast<float>(dimensions.width), static_cast<float>(dimensions.height) });
    // TODO: input
    // Clay_SetPointerState(Clay_Vector2{ mousePositionX, mousePositionY }, isMouseDown);
    // Clay_UpdateScrollContainers(true, (Clay_Vector2) { mouseWheelX, mouseWheelY }, deltaTime);
    Clay_BeginLayout();

    processElement(mTarget);

    Clay_RenderCommandArray renderCommands = Clay_EndLayout(mDeltatime);
    mRenderData->ca = &renderCommands;
    mRenderData->cb = &commandBuffers;
    mRenderData->target = mTarget;
    mRenderData->instances.reserve(4096);
    draw(*mDrawData);
}
