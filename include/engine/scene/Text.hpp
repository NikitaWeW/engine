#pragma once
#include <cstdint>
#include <map>
#include <string>

#include "engine/core/ECS.hpp"
#include "msdfgen.h"
#include "glm/glm.hpp"

namespace egn::text {

using unicode_t = uint32_t;

struct Padding {
    int left = 0;
    int right = 0;
    int bottom = 0;
    int up = 0;
};

struct GlyphGeometry {
    int32_t index = 0;

    float geometryScale;

    msdfgen::Shape shape;

    struct Advance {
        int x;
        int y;
    } advance;
    struct Bearing {
        int x;
        int y;
    } bearing;
    struct Box {
        int x0 = 0;
        int y0 = 0;
        int x1 = 0;
        int y1 = 0;
    } box;
};

struct Font {
    struct Metrics {
        /// The size of one EM.
        float emSize = 0;
        /// The vertical position of the ascender relative to the baseline.
        int ascender = 0;
        /// The vertical position of the descender relative to the baseline.
        int descender = 0;
        /// The vertical difference between consecutive baselines.
        int lineHeight = 0;
        /// The vertical position and thickness of the underline.
        int underlineY = 0;
        int underlineThickness = 0;
    };
    struct Variation {
        struct Axis {
            std::string tag;
            float minValue;
            float defaultValue;
            float maxValue;
        };
    };
    
    std::string name;
    
    Metrics metrics;
    std::vector<GlyphGeometry> glyphs;
    std::map<unicode_t, uint32_t> glyphsByCodepoint;
    std::map<std::pair<int, int>, int> kerning; // codepoints I think
};

struct FontCollection {
    std::vector<Font> fonts;
};

struct TextAtlas { };

FontCollection loadFont(void const *data);

}
