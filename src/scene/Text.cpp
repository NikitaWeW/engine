// Fucking pain:
// - Variation axis
//   - Interpolation
// - Ligatures
// - Dynamically loading glyphs on demand etc
// - Hinting

#include "engine/scene/Text.hpp"
#include "stb_truetype.h"

using namespace egn::text;

#define BYTE(p) (* (stbtt_uint8 *) (p))
#define CHAR(p) (* (stbtt_int8 *) (p))

// clang-format off
static constexpr uint16_t USHORT(uint8_t *p) { return p[0]*256 + p[1]; }
static constexpr int16_t SHORT(uint8_t *p)   { return p[0]*256 + p[1]; }
static constexpr uint32_t ULONG(uint8_t *p)  { return (p[0]<<24) + (p[1]<<16) + (p[2]<<8) + p[3]; }
static constexpr int32_t LONG(uint8_t *p)    { return (p[0]<<24) + (p[1]<<16) + (p[2]<<8) + p[3]; }
static constexpr float FIXED(int32_t v)      { return v / double(v << 16); }
// clang-format on

FontCollection egn::text::loadFont(void const *data) {
    int num = stbtt_GetNumberOfFonts(static_cast<unsigned char const *>(data));

    FontCollection fonts;

    for(int i = 0; i < num; ++i) {
        Font &font = fonts.fonts.emplace_back();
        stbtt_fontinfo info;
        if(!stbtt_InitFont(&info, static_cast<unsigned char const *>(data), i)) {
            LOG_ERROR("Failed to init font {}", i);
            continue;
        }
        font.name = std::string(stbtt_GetFontNameDefault(&info, nullptr, 0), '\0');
        stbtt_GetFontNameDefault(&info, font.name.data(), font.name.size());
        LOG_TRACE("processing {} {}", i, font.name);

        font.metrics.emSize = stbtt_ScaleForMappingEmToPixels(&info, 1.0f);
        stbtt_GetFontVMetrics(&info, &font.metrics.ascender, &font.metrics.descender, &font.metrics.lineHeight);
        stbtt_GetFontUnderlineMetrics(&info, &font.metrics.underlineY, &font.metrics.underlineThickness);

        font.glyphs.reserve(font.glyphs.capacity() + info.numGlyphs);
        for(int glyphIndex = 0; glyphIndex < info.numGlyphs; ++glyphIndex) {
            GlyphGeometry &glyphInfo = font.glyphs.emplace_back();
            glyphInfo.index = glyphIndex;
            assert(static_cast<size_t>(glyphInfo.index) == font.glyphs.size() - 1);

            stbtt_GetGlyphBox(&info, glyphIndex, &glyphInfo.box.x0, &glyphInfo.box.y0, &glyphInfo.box.x1, &glyphInfo.box.y1);
            stbtt_GetGlyphHMetrics(&info, glyphIndex, &glyphInfo.advance.x, &glyphInfo.bearing.x);
            stbtt_GetGlyphVMetrics(&info, glyphIndex, &glyphInfo.advance.y, &glyphInfo.bearing.y);
            stbtt_vertex *vertices = nullptr;
            int numVertices = stbtt_GetGlyphShape(&info, glyphIndex, &vertices);
            assert(vertices);

            msdfgen::Contour contour;
            contour.edges.reserve(numVertices);
            for(int i = 1; i < numVertices; ++i) {
                auto &prev = vertices[i - 1];
                auto &vertex = vertices[i];
                switch(vertex.type) {
                    case STBTT_vmove:
                        if(!contour.edges.empty()) {
                            glyphInfo.shape.addContour(contour);
                        }
                        contour.edges.clear();
                        break;
                    case STBTT_vline:
                        // clang-format off
                        contour.addEdge(
                            msdfgen::EdgeHolder(
                                msdfgen::Point2(prev.x, prev.y), 
                                msdfgen::Point2(vertex.x, vertex.y)));
                        break;
                    case STBTT_vcurve:
                        contour.addEdge(msdfgen::EdgeHolder(
                            msdfgen::Point2(prev.x, prev.y),
                            msdfgen::Point2(vertex.cx, vertex.cy), 
                            msdfgen::Point2(vertex.x, vertex.y)));
                        break;
                    case STBTT_vcubic:
                        contour.addEdge(msdfgen::EdgeHolder(
                            msdfgen::Point2(prev.x, prev.y), 
                            msdfgen::Point2(vertex.cx, vertex.cy),
                            msdfgen::Point2(vertex.cx1, vertex.cy1), 
                            msdfgen::Point2(vertex.x, vertex.y)));
                        break;
                        // clang-format on
                    default: LOG_ERROR("Vertex {} has unknown type!", i); break;
                }
            }
            if(!contour.edges.empty()) {
                glyphInfo.shape.addContour(contour);
            }

            stbtt_FreeShape(&info, vertices);
        }

        std::vector<stbtt_kerningentry> kerning(stbtt_GetKerningTableLength(&info));
        stbtt_GetKerningTable(&info, kerning.data(), kerning.size());

        for(auto const &entry : kerning) {
            font.kerning[{ entry.glyph1, entry.glyph2 }] = entry.advance;
        }

        auto name = stbtt_find_table(&info, "name");

        auto fvar = stbtt_find_table(&info, "fvar");
        if(fvar) {
            uint16_t majorVersion = USHORT(info.data + fvar + 0); // Set to 1.
            uint16_t minorVersion = USHORT(info.data + fvar + 2); // Set to 0.
            uint16_t offsetToData = USHORT(info.data + fvar + 4); // Offset in bytes from the beginning of the table to the beginning of the first axis data.
            uint16_t countSizePairs = USHORT(info.data + fvar + 6); // Axis + instance = 2.
            uint16_t axisCount = USHORT(info.data + fvar + 8); // The number of style axes in this font.
            uint16_t axisSize = USHORT(info.data + fvar + 10); // The number of bytes in each gxFontVariationAxis record. Set to 20 bytes.
            uint16_t instanceCount = USHORT(info.data + fvar + 12); // The number of named instances for the font found in the sfntInstance array.
            uint16_t instanceSize = USHORT(info.data + fvar + 14); // The number of bytes in each sfntInstance. See below.

            for(auto axis = info.data + fvar + 14; axis < info.data + fvar + 14 + axisCount * 20; axis += 20) {
                char const *axisTag = reinterpret_cast<char const *>(axis + 0); // Axis name.
                float minValue = FIXED(ULONG(axis + 4)); // The minimum style coordinate for the axis.
                float defaultValue = FIXED(ULONG(axis + 8)); // The default style coordinate for the axis.
                float maxValue = FIXED(LONG(axis + 12)); // The maximum style coordinate for the axis.
                uint16_t nameID = USHORT(axis + 18); // The designation in the 'name' table.
                auto name = std::string(stbtt_GetName(&info, nameID, nullptr, 0), '\0');
                stbtt_GetName(&info, nameID, font.name.data(), font.name.size());
                // font.v
                // uint16_t flags = USHORT(axis + 16); // Set to zero.
            }
            for(auto instance = info.data + fvar + 14 + axisCount * 20; instance < info.data + fvar + 14 + axisCount * 20 + instanceCount * ; instance += ) {
                uint16_t nameID = USHORT(instance + 0); // The name of the defined instance coordinate. Similar to the nameID in the variation axis record, this identifies a name in the font's 'name' table.
                uint16_t flags = USHORT(instance + 2); // Set to zero.
                // fixed32_t coord[axisCount] 	This is the coordinate of the defined instance.
                // uint16_t psNameID 	(Optional) The PostScript name of the defined instance coordinate. Similar to the nameID above, this identifies a name in the font's 'name' table. The corresponding 'name' table entry should be a valid PostScript name.
            }

            assert(majorVersion == 1 && minorVersion == 0);
        }

        auto gvar = stbtt_find_table(&info, "gvar");
        if(gvar) {
            auto version = USHORT(info.data + gvar + 0); // Version number of the glyph variations table (1 for the current version).
            auto axisCount = USHORT(info.data + gvar + 2); // The number of style axes for this font. This must be the same number as axisCount in the 'fvar' table.
            auto sharedCoordCount = USHORT(info.data + gvar + 4); // The number of shared coordinates.
            auto offsetToCoord = ULONG(info.data + gvar + 6); // Byte offset from the beginning of this table to the list of shared style coordinates.
            auto glyphCount = USHORT(info.data + gvar + 8); // The number of glyphs in this font; this should match the number of the glyphs store elsewhere in the font.
            auto flags = USHORT(info.data + gvar + 10); // Bit-field that gives the format of the offset array that follows. If the flag is 0, the type is uint16. If the flag is 1, the type is unit 32.
            auto offsetToData = USHORT(info.data + gvar + 12); // Byte offset from the beginning of this table to the first glyph glyphVariationData.

            assert(version == 1);

            for(void *glyphVariationData = info.data + offsetToData; glyphVariationData < info.data + offsetToData + glyphCount;) {
                uint16_t tupleCount = USHORT(static_cast<uint8_t *>(glyphVariationData) + 0);
                uint16_t offsetToData = USHORT(static_cast<uint8_t *>(glyphVariationData) + 2);
                uint16_t tuples_share_point_numbers = tupleCount & 0x8000;
                uint16_t tuple_count_mask = tupleCount & 0x0FFF;

                auto tupleStart = static_cast<uint8_t *>(glyphVariationData) + 4;
                for(uint32_t tuple = 0; tuple < tupleCount; ++tuple) {
                    uint16_t tupleSize = USHORT(tupleStart + 0);
                    uint16_t tupleIndex = USHORT(tupleStart + 2);

                    int bump = 4;
                    if(tupleIndex & 0x8000) {
                        bump += axisCount * sizeof(float);
                    }
                    if(tupleIndex & 0x4000) {
                        bump += 2 * axisCount * sizeof(float);
                    }
                    tupleStart += bump;
                }

                // glyphVariationData += ;
            }
        }

        auto gsub = stbtt_find_table(&info, "gsub");
        if(gsub) {

        }
    }

    return fonts;
}
