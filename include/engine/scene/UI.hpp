// Props to clay

#pragma once
#include "engine/core/ECS.hpp"
#include "engine/scene/Scene.hpp"
#include "engine/core/vk.hpp"

namespace egn::ui {

// Component
struct Element { };

// Component
// Controls various settings that affect the size and position of an element, as well as the sizes and positions
// of any child elements.
struct Layout {
    // Controls the sizing of this element along one axis inside its parent container.
    struct SizingAxis {
        enum class Type {
            // (default) Wraps tightly to the size of the element's contents.
            Fit,
            // Expands along this axis to fill available space in the parent element, sharing it with other GROW elements.
            Grow,
            // Expects 0-1 range. Clamps the axis size to a percent of the parent container's axis size minus padding and child gaps.
            Percent,
            // Clamps the axis size to an exact size in pixels.
            Fixed,
        };

        union {
            struct {
                float min = 0.0f;
                float max = 0.0f;
            }; // Controls the minimum and maximum size in pixels that this element is allowed to grow or shrink to, overriding sizing types such as FIT or GROW.
            float percent; // Expects 0-1 range. Clamps the axis size to a percent of the parent container's axis size minus padding and child gaps.
        } size;
        Type type = Type::Fit; // Controls how the element takes up space inside its parent container.
    };
    struct Sizing {
        SizingAxis width;
        SizingAxis height;
    };
    // Controls "padding" in pixels, which is a gap between the bounding box of this element and where its children
    struct Padding {
        uint16_t left = 0;
        uint16_t right = 0;
        uint16_t top = 0;
        uint16_t bottom = 0;
    };

    // Controls how child elements are aligned on each axis.
    struct ChildAlignment {
        // Controls the alignment along the x axis (horizontal) of child elements.
        enum class X {
            // (Default) Aligns child elements to the left hand side of this element, offset by padding.width.left
            Left,
            // Aligns child elements to the right hand side of this element, offset by padding.width.right
            Right,
            // Aligns child elements horizontally to the center of this element
            Center,
        };

        // Controls the alignment along the y axis (vertical) of child elements.
        enum class Y {
            // (Default) Aligns child elements to the top of this element, offset by padding.width.top
            Top,
            // Aligns child elements to the bottom of this element, offset by padding.width.bottom
            Bottom,
            // Aligns child elements vertically to the center of this element
            Center,
        };

        X x; // Controls alignment of children along the x axis.
        Y y; // Controls alignment of children along the y axis.
    };

    // Controls the direction in which child elements will be automatically laid out.
    enum class Direction {
        // (Default) Lays out child elements from left to right with increasing x.
        LeftToRight,
        // Lays out child elements from top to bottom with increasing y.
        TopToBottom,
    };

    Sizing sizing; // Controls the sizing of this element inside it's parent container, including FIT, GROW, PERCENT and FIXED sizing.
    Padding padding; // Controls "padding" in pixels, which is a gap between the bounding box of this element and where its children will be placed.
    uint16_t childGap; // Controls the gap in pixels between child elements along the layout axis.
    ChildAlignment childAlignment; // Controls how child elements are aligned on each axis.
    Direction direction; // Controls the direction in which child elements will be automatically laid out.
};

// Component
// Controls various settings related to "floating" elements, which are elements that "float" above other elements, potentially overlapping their boundaries,
// and not affecting the layout of sibling or parent elements.
struct FloatingElement {
    // Controls where a floating element is offset relative to its parent element.
    // Note: see <img src="https://github.com/user-attachments/assets/b8c6dfaa-c1b1-41a4-be55-013473e4a6ce />
    // and <img src="https://github.com/user-attachments/assets/ebe75e0d-1904-46b0-982d-418f929d1516 /> for a visual explanation.
    struct AttachPoints {
        enum class Type {
            LeftTop,
            LeftCenter,
            LeftBottom,
            CenterTop,
            CenterCenter,
            CenterBottom,
            RightTop,
            RightCenter,
            RightBottom,
        };

        Type element; // Controls the origin point on a floating element that attaches to its parent.
        Type parent; // Controls the origin point on the parent element that the floating element attaches to.
    };

    // Controls how mouse pointer events like hover and click are captured or passed through to elements underneath a floating element.
    enum class PointerCaptureMode {
        // (default) "Capture" the pointer event and don't allow events like hover and click to pass through to elements underneath.
        Capture,
        Parent,
        // Transparently pass through pointer events like hover and click to elements underneath the floating element.
        Passthrough,
    };

    enum class AttachToElement {
        // (default) Disables floating for this element.
        None,
        // Attaches this floating element to its parent, positioned based on the .attachPoints and .offset fields.
        Parent,
        // Attaches this floating element to an element with a specific ID, specified with the .parent field. positioned based on the .attachPoints and .offset fields.
        ElementWithId,
        // Attaches this floating element to the root of the layout, which combined with the .offset field provides functionality similar to "absolute positioning".
        Root,
    };
    enum class ClipToElement {
        // (default) - The floating element does not inherit clipping.
        None,
        // The floating element is clipped to the same clipping rectangle as the element it's attached to.
        AttachedParent
    };

    // Offsets this floating element by the provided x,y coordinates from its attachPoints.
    glm::vec2 offset;
    // Expands the boundaries of the outer floating element without affecting its children.
    glm::vec2 expand;
    // When used in conjunction with .attachTo = ELEMENT_WITH_ID, attaches this floating element to the element in the hierarchy with the provided ID.
    // Hint: attach the ID to the other element with .id = ID("yourId"), and specify the id the same way, with .parent = ID("yourId").id
    Entity parent;
    // Controls the z index of this floating element and all its children. Floating elements are sorted in ascending z order before output.
    // zIndex is also passed to the renderer for all elements contained within this floating element.
    int16_t zIndex;
    // Controls how mouse pointer events like hover and click are captured or passed through to elements underneath / behind a floating element.
    AttachPoints attachPoints;
    // Controls how mouse pointer events like hover and click are captured or passed through to elements underneath a floating element.
    PointerCaptureMode pointerCaptureMode = PointerCaptureMode::Capture;
    // Controls which element a floating element is "attached" to (i.e. relative offset from).
    AttachToElement attachTo = AttachToElement::None;
    // Controls whether or not a floating element is clipped to the same clipping rectangle as the element it's attached to.
    ClipToElement clipTo = ClipToElement::None;
};

// Component
// Controls the axis on which an element switches to "scrolling", which clips the contents and allows scrolling in that direction.
struct ClipElement {
    bool horizontal; // Clip overflowing elements on the X axis.
    bool vertical; // Clip overflowing elements on the Y axis.
    glm::vec2 childOffset; // Offsets the x,y positions of all child elements. Used primarily for scrolling containers.
};

// Component
// Controls the "radius", or corner rounding of elements, including rectangles, borders and images.
// The rounding is determined by drawing a circle inset into the element corner by (radius, radius) pixels.
struct CornerRadius {
    float topLeft = 0.0f;
    float topRight = 0.0f;
    float bottomLeft = 0.0f;
    float bottomRight = 0.0f;
};

// Component
struct BackgroundColor {
    glm::vec4 color;
};

// Component
struct OverlayColor {
    glm::vec4 color;
};

// Component
struct Image {
    Entity image; // egn::Image
    Rect2D area;
    ImageAddressMode addressMode = ImageAddressMode::Repeat;
};

// Component
struct RenderImage {
    Entity image; // vk::Image
};

// Component
struct Border {
    struct Size {
        uint16_t left = 0;
        uint16_t right = 0;
        uint16_t top = 0;
        uint16_t bottom = 0;
        // Creates borders between each child element, depending on the .layoutDirection.
        // e.g. for LEFT_TO_RIGHT, borders will be vertical lines, and for TOP_TO_BOTTOM borders will be horizontal lines.
        // .betweenChildren borders will result in individual RECTANGLE render commands being generated.
        uint16_t betweenChildren = 0;
    };

    glm::vec4 color;
    Size size;
};

// Component
struct Text {
    enum class WrapMode {
        None,
        Newline,
        Whitespace,
        Character,
    };
    enum class Alignment {
        Left,
        Center,
        Right,
    };

    glm::vec4 color;

    Entity font;
    // Controls the size of the font.
    uint16_t fontSize;
    // Controls extra horizontal spacing between characters.
    uint16_t letterSpacing;
    // Controls additional vertical space between wrapped lines of text.
    uint16_t lineHeight;
    // Values for the variation axis tags.
    std::map<std::string, uint32_t> variation;
    // Controls how text "wraps", that is how it is broken into multiple lines when there is insufficient horizontal space.
    WrapMode wrapMode;
    // Controls how wrapped lines of text are horizontally aligned within the outer text bounding box.
    Alignment textAlignment;

};

// Component
struct Transition {

};

// Component
// The root ui element
struct Target { 
    // The target renderer
    std::string name = "ui_renderer";
};

struct CustomElement {
    using Callback_t = void (VkCommandBuffer *cb, Entity element, VkExtent2D extent);

    std::function<Callback_t> callback;
};

}
