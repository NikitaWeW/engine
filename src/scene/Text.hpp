#pragma once
#include "stb_truetype.h"
#include "msdfgen.h"

namespace egn {

struct FontMetrics {
        /// The size of one EM.
        float emSize = 0;
        /// The vertical position of the ascender relative to the baseline.
        float ascenderY = 0; 
        /// The vertical position of the descender relative to the baseline.
        float descenderY = 0;
        /// The vertical difference between consecutive baselines.
        float lineHeight = 0;
        /// The vertical position and thickness of the underline.
        float underlineY = 0;
        float underlineThickness = 0;
};

struct TextAtlas {
    
};

}