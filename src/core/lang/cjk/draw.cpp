// See draw.h.
#include "core/lang/cjk/draw.h"

#include "core/diag/guard.h"

#include <algorithm>

namespace core::lang::cjk {
namespace {

uint16_t Blend(uint16_t under, uint16_t color, unsigned coverage)
{
    const auto mix = [&](int shift, unsigned most) {
        const unsigned a = (under >> shift) & most, b = (color >> shift) & most;
        return ((a * (255 - coverage) + b * coverage + 127) / 255) << shift;
    };
    return static_cast<uint16_t>(mix(11, 31) | mix(5, 63) | mix(0, 31));
}

void Paint(const Canvas &c, const Glyph &g, int x, int y, uint16_t color)
{
    const int left = std::max({x, c.left, 0}), right = std::min({x + g.width, c.right, c.width});
    const int top = std::max({y, c.top, 0}), bottom = std::min({y + g.height, c.bottom, c.height});
    for (int py = top; py < bottom; ++py) {
        const unsigned char *mask = g.mask + (py - y) * g.width - x;
        uint16_t *row = c.pixels + static_cast<ptrdiff_t>(py) * c.pitch;
        for (int px = left; px < right; ++px) {
            const unsigned coverage = mask[px];
            if (coverage == 255) {
                row[px] = color;
            }
            else if (coverage) {
                row[px] = Blend(row[px], color, coverage);
            }
        }
    }
}

// A letter of the game's font; false: it has no picture there.
bool PaintLetter(const Canvas &c, const Style &s, char32_t character, int x, int baseline)
{
    const LetterPictures::Picture &p = s.letters->of[character - LetterWidths::kFirst];
    if (!p.pixels) {
        return false;
    }
    x += p.x;
    const int y = baseline - s.letterLine + p.y;
    const int left = std::max({x, c.left, 0}), right = std::min({x + p.width, c.right, c.width});
    const int top = std::max({y, c.top, 0}), bottom = std::min({y + p.height, c.bottom, c.height});
    for (int py = top; py < bottom; ++py) {
        const uint16_t *from = p.pixels + static_cast<ptrdiff_t>(py - y) * p.width - x;
        uint16_t *row = c.pixels + static_cast<ptrdiff_t>(py) * c.pitch;
        for (int px = left; px < right; ++px) {
            if (from[px] != LetterPictures::kEmpty) {
                row[px] = s.letters->mask ? s.main : from[px];
            }
        }
    }
    return true;
}

} // namespace

int DrawLine(const Canvas &canvas, std::string_view text, int x, int baseline, const Format &format, const Style &style,
             const Style *links, int link)
{
    // Every picture first, so that an error in one leaves no half a line.
    Walk first(text, format, x, link);
    for (Item i; first.Next(&i);) {
        if (i.type == Item::Ink) {
            format.face->Get(i.character);
        }
    }
    if (!core::diag::Enabled(FontFeature())) {
        return x;
    }
    for (const int step : {2, 1, 0}) { // from the main color: where the shadow ends, the edge, the letters
        Walk walk(text, format, x, link);
        Item i;
        while (walk.Next(&i)) {
            if (i.type != Item::Ink) {
                continue;
            }
            const Style &s = links && i.link != kNoLink ? *links : style;
            if (s.letters && format.letters && format.letters->Of(i.character)) {
                if (step != 0 ? s.letters->of[i.character - LetterWidths::kFirst].pixels != nullptr
                              : PaintLetter(canvas, s, i.character, i.x, baseline)) {
                    continue;
                }
            }
            if (step == 2 ? !s.fades : step == 1 && !s.HasEdge()) {
                continue;
            }
            const Glyph g = format.face->Get(i.character);
            if (!g.mask) {
                continue;
            }
            const int px = i.x + g.x + (s.edgeX < 0 ? 1 : 0) + step * s.edgeX;
            const int py = baseline + g.y + (s.edgeY < 0 ? 1 : 0) + step * s.edgeY;
            Paint(canvas, g, px, py, step == 2 ? s.fade : step == 1 ? s.edge : s.main);
        }
    }
    return x + Measure(text, format, link);
}

} // namespace core::lang::cjk
