#include "engine/renderer/UiRenderer.hpp"
#include "clay.h"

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
}
static Clay_ElementDeclaration getElement(egn::Entity e) {
    Clay_ElementDeclaration res;

    if(e.contains<egn::ui::Layout>()) {
        res.layout = getLayout(e.get<egn::ui::Layout>());
    }
    if(e.contains<egn::ui::FloatingElementConfig>()) {
        res.floating = getFloating(e.get<egn::ui::FloatingElementConfig>());
    }
}
static void processElement(egn::Entity e) {
    Clay__OpenElementWithId(getId(e));
    Clay__ConfigureOpenElement(getElement(e));
    
    for(auto e : e.children()) {
        if(e.contains<>()) {
            processElement(e);
        }
    }

    Clay__CloseElement();
}

void egn::UiRenderer::setRoot(Entity e) {
    mRoot = e;
}
void egn::UiRenderer::preFrame(RestrictedEntity<vk::Image> target, uint) {
    assert(mRoot.valid());
    mTarget = target;

    Clay_BeginLayout();

    processElement(target);

    Clay_RenderCommandArray renderCommands = Clay_EndLayout(deltaTime);
}
void egn::UiRenderer::render(CommandBuffers &commandBuffers) {
}
