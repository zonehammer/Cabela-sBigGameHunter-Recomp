// Cabela's Big Game Hunter's button pictures, drawn again: sharper for an Xbox pad, and for a
// PlayStation pad or the keyboard and mouse. Plain functions with no runtime dependencies but the
// letters' font, so they can be tried without the game (tools/button_sheet.cpp).
//
// Menus, HUD and texts all write their buttons with one font of symbols, whose picture is
// "fnsymbols_xbox360": 512 x 512 (DXT5), 64 pixels to a symbol, eight in a row, 33 of them. It is
// recognised by a hash of its contents (kSheetHash). The font leaves as much room as the game's
// own drawing takes, so all of these keep to the same outlines.
// The game's look: a thick dark green line round everything, glossy coloured balls, pale steel
// plates with black letters, sticks and crosses of grey cast metal, what to press in gold.
// The four slanted arrows (28 to 31) aren't buttons and stay as they are.
#pragma once
#include "cbgh_letters.h"
#include "prompt_art.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <iterator>
#include <vector>

namespace cbgh::icons
{
    using prompt_art::Label;
    using prompt_art::Rgba;
    using prompt_art::Seg;

    enum class Style { Xbox, PlayStation, Keyboard };
    constexpr int kSide = 512, kCell = 64;
    constexpr uint64_t kSheetHash = 0xF329591311A877C4ull;

    // In the sheet's order. L< is the left stick pushed left; DPAD_UD up or down.
    inline constexpr const char* kButtons[] = {
        "START", "BACK", "L", "R", "A", "B", "X", "Y",
        "LB", "RB", "LT", "RT", "DPAD_UP", "DPAD_DOWN", "DPAD_LEFT", "DPAD_RIGHT",
        "LTHUMB", "RTHUMB", "R<", "R>", "R^", "Rv", "L<", "L>",
        "L^", "Lv", "DPAD_UD", "DPAD_LR", "", "", "", "",
        "DPAD_ALL",
    };

    struct Canvas
    {
        int w = 0, h = 0;
        std::vector<uint8_t> px;
    };

    // Another picture as the GPU's own filter would enlarge it.
    inline Canvas Enlarge(const std::vector<Rgba>& src, int w, int h, int scale)
    {
        Canvas c{ w * scale, h * scale, {} };
        c.px.resize(size_t(c.w) * c.h * 4);
        for (int y = 0; y < c.h; y++)
        {
            const float fy = (y + 0.5f) / scale - 0.5f;
            const int y0 = int(std::floor(fy));
            const float ty = fy - y0;
            const Rgba *up = &src[size_t(std::clamp(y0, 0, h - 1)) * w], *down = &src[size_t(std::clamp(y0 + 1, 0, h - 1)) * w];
            for (int x = 0; x < c.w; x++)
            {
                const float fx = (x + 0.5f) / scale - 0.5f;
                const int x0 = int(std::floor(fx)), l = std::clamp(x0, 0, w - 1), r = std::clamp(x0 + 1, 0, w - 1);
                const float tx = fx - x0;
                auto mix = [&](uint8_t a, uint8_t b, uint8_t d, uint8_t e) {
                    return uint8_t((a * (1 - tx) + b * tx) * (1 - ty) + (d * (1 - tx) + e * tx) * ty + 0.5f);
                };
                uint8_t* o = &c.px[(size_t(y) * c.w + x) * 4];
                o[0] = mix(up[l].r, up[r].r, down[l].r, down[r].r);
                o[1] = mix(up[l].g, up[r].g, down[l].g, down[r].g);
                o[2] = mix(up[l].b, up[r].b, down[l].b, down[r].b);
                o[3] = mix(up[l].a, up[r].a, down[l].a, down[r].a);
            }
        }
        return c;
    }

    // ---- Drawing: a function gives the colour at a point, in the texture's own pixels ----
    struct Ink
    {
        float r = 0, g = 0, b = 0, a = 0;
        void Over(float r_, float g_, float b_, float a_)
        {
            a_ = std::clamp(a_, 0.0f, 1.0f);
            const float oa = a_ + a * (1 - a_);
            if (oa <= 0)
                return;
            r = (r_ * a_ + r * a * (1 - a_)) / oa;
            g = (g_ * a_ + g * a * (1 - a_)) / oa;
            b = (b_ * a_ + b * a * (1 - a_)) / oa;
            a = oa;
        }
    };
    template <typename F>
    Canvas Paint(int w, int h, float scale, F&& shade)
    {
        Canvas c{ w, h, {} };
        c.px.resize(size_t(w) * h * 4);
        constexpr int kSub = 4;
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++)
            {
                float sum[4] = {};
                for (int j = 0; j < kSub; j++)
                    for (int i = 0; i < kSub; i++)
                    {
                        const Ink p = shade((x + (i + 0.5f) / kSub) / scale, (y + (j + 0.5f) / kSub) / scale);
                        sum[0] += p.r * p.a, sum[1] += p.g * p.a, sum[2] += p.b * p.a, sum[3] += p.a;
                    }
                uint8_t* d = &c.px[(size_t(y) * w + x) * 4];
                if (sum[3] <= 0)
                    continue;
                for (int k = 0; k < 3; k++)
                    d[k] = uint8_t(std::clamp(sum[k] / sum[3] + 0.5f, 0.0f, 255.0f));
                d[3] = uint8_t(std::min(255.0f, sum[3] / (kSub * kSub) * 255 + 0.5f));
            }
        return c;
    }
    inline float Step(float a, float b, float v) { const float t = std::clamp((v - a) / (b - a), 0.0f, 1.0f); return t * t * (3 - 2 * t); }
    inline float Mix(float a, float b, float t) { return a + (b - a) * t; }
    inline float RoundBox(float x, float y, float hx, float hy, float r)   // below 0 inside
    {
        const float dx = std::fabs(x) - hx + r, dy = std::fabs(y) - hy + r;
        return std::hypot(std::max(dx, 0.0f), std::max(dy, 0.0f)) + std::min(std::max(dx, dy), 0.0f) - r;
    }

    // What is on a button: letters or a sign. Dist: how far a point (from the middle) is outside.
    struct Mark
    {
        std::vector<Seg> segs;
        float width = 6, ring = 0;
        std::vector<float> field;   // letters: their distances at kField x kField points
        static constexpr int kField = 256;
        static constexpr float kReach = 60;
        float Dist(float x, float y) const
        {
            if (!field.empty())
            {
                const float k = (kField - 1) / (2 * kReach), fx = std::clamp((x + kReach) * k, 0.0f, kField - 1.001f), fy = std::clamp((y + kReach) * k, 0.0f, kField - 1.001f);
                const int i = int(fx), j = int(fy);
                const float u = fx - i, v = fy - j, *f = &field[size_t(j) * kField + i];
                return (f[0] * (1 - u) + f[1] * u) * (1 - v) + (f[kField] * (1 - u) + f[kField + 1] * u) * v;
            }
            float d = ring > 0 ? std::fabs(std::hypot(x, y) - ring) - width / 2 : 1e9f;
            for (auto& s : segs)
                d = std::min(d, prompt_art::SegDist(x, y, s) - width / 2);
            return d;
        }
        void Outline(const std::vector<Seg>& lines)
        {
            field.resize(size_t(kField) * kField);
            for (int j = 0; j < kField; j++)
                for (int i = 0; i < kField; i++)
                {
                    const float x = (2.0f * i / (kField - 1) - 1) * kReach, y = (2.0f * j / (kField - 1) - 1) * kReach;
                    float d = 1e9f;
                    int turns = 0;
                    for (auto& s : lines)
                    {
                        d = std::min(d, prompt_art::SegDist(x, y, s));
                        if ((s.y0 <= y) != (s.y1 <= y) && s.x0 + (y - s.y0) / (s.y1 - s.y0) * (s.x1 - s.x0) > x)
                            turns += s.y1 > s.y0 ? 1 : -1;
                    }
                    field[size_t(j) * kField + i] = turns ? -d : d;
                }
        }
    };
    // A word no wider and no higher than this, in the middle.
    inline Mark Words(const std::string& text, float wide, float high)
    {
        Mark m;
        if (text.size() == 1 && std::strchr("<>^v", text[0]))   // the arrow keys: a drawn arrow
        {
            const float s = high * 0.5f, k = s * 0.8f;
            const int way = text[0] == '<' ? 0 : text[0] == '>' ? 1 : text[0] == '^' ? 2 : 3;
            auto turned = [&](float a, float b, float c, float d) {   // drawn pointing left
                auto t = [&](float x, float y, float& ox, float& oy) {
                    ox = way == 0 ? x : way == 1 ? -x : y, oy = way < 2 ? y : way == 2 ? x : -x;
                };
                Seg g;
                t(a, b, g.x0, g.y0), t(c, d, g.x1, g.y1);
                m.segs.push_back(g);
            };
            turned(-s, 0, s, 0), turned(-s, 0, -s + k, -k), turned(-s, 0, -s + k, k);
            m.width = high * 0.24f;
            return m;
        }
        if (const auto lines = letters::Word(text, 0, 0, wide, high); !lines.empty())
        {
            m.Outline(lines);
            return m;
        }
        Label l;   // no font on this PC: plain strokes
        l.text = text;
        std::vector<prompt_art::Box> none;
        prompt_art::LabelStrokes(l, 0, 0, wide, high, m.segs, none, m.width);
        return m;
    }
    // A cross, B circle, X square, Y triangle; s: half its size.
    inline Mark Sign(char pad, float s)
    {
        Mark m;
        m.width = s * 0.42f;
        if (pad == 'A')
            m.segs = { { -s * 0.8f, -s * 0.8f, s * 0.8f, s * 0.8f }, { s * 0.8f, -s * 0.8f, -s * 0.8f, s * 0.8f } };
        else if (pad == 'B')
            m.ring = s * 0.92f;
        else if (pad == 'X')
        {
            const float k = s * 0.78f;
            m.segs = { { -k, -k, k, -k }, { k, -k, k, k }, { k, k, -k, k }, { -k, k, -k, -k } };
        }
        else
            m.segs = { { 0, -s * 1.02f, s * 0.98f, s * 0.64f }, { s * 0.98f, s * 0.64f, -s * 0.98f, s * 0.64f }, { -s * 0.98f, s * 0.64f, 0, -s * 1.02f } };
        return m;
    }

    // ---- The game's materials ----
    struct Colour { float r, g, b; };
    inline constexpr Colour kLine{ 6, 24, 8 }, kGold{ 255, 206, 4 };
    // Soft edge: 1 inside, 0 outside, over a pixel of the game's picture.
    inline float In(float d, float soft = 0.45f) { return 1 - Step(-soft, soft, d); }
    inline void Fill(Ink& p, Colour c, float a, float k = 1) { p.Over(std::min(c.r * k, 255.0f), std::min(c.g * k, 255.0f), std::min(c.b * k, 255.0f), a); }
    inline void Letters(Ink& p, const Mark& m, float x, float y, Colour c, float edge = 0, Colour e = kLine)
    {
        const float d = m.Dist(x, y);
        if (edge > 0)
            Fill(p, e, In(d - edge, 0.7f));
        Fill(p, c, In(d));
    }
    // A glossy ball: lit from the upper right, with a second light along its lower left edge.
    inline void Ball(Ink& p, float x, float y, float r, Colour c)
    {
        const float d = std::hypot(x, y), up = std::clamp(y / r * 0.5f + 0.5f, 0.0f, 1.0f);
        Fill(p, kLine, In(d - r - 2.6f));
        Fill(p, c, In(d - r), Mix(1.04f, 0.70f, up) * Mix(1.0f, 0.74f, Step(r * 0.70f, r, d)));
        const float hi = Step(r * 0.52f, r * 0.80f, d) * (1 - Step(r * 0.84f, r * 0.94f, d));
        p.Over(255, 255, 255, hi * Step(0.45f, 1.0f, (x - y) / (d + 0.01f) / 1.4142f) * 0.80f);
        p.Over(255, 255, 255, hi * Step(0.60f, 1.0f, (y - x) / (d + 0.01f) / 1.4142f) * 0.22f);
    }
    // A plate of pale steel; d: how far outside its shape, up: 0 its top, 1 its foot.
    inline void Plate(Ink& p, float d, float up)
    {
        Fill(p, kLine, In(d - 2.4f));
        const float v = Mix(1.0f, 0.86f, up);
        p.Over(150 * v, 158 * v, 172 * v, In(d));
        p.Over(222 * v, 229 * v, 240 * v, 1 - Step(-3.2f, -0.9f, d));
        p.Over(255, 255, 255, (1 - Step(-4.4f, -1.4f, d)) * (1 - Step(0.05f, 0.42f, up)) * 0.55f);
    }
    // The grain of the cast metal, the same at every size.
    inline float Grain(float x, float y)
    {
        auto at = [](int i, int j) { uint32_t n = uint32_t(i * 374761393 + j * 668265263); n = (n ^ (n >> 13)) * 1274126177u; return float((n ^ (n >> 16)) & 255) / 255; };
        float v = 0, amp = 0.6f;
        for (float f : { 0.30f, 0.75f })
        {
            const float u = x * f + 90, w = y * f + 90;
            const int i = int(std::floor(u)), j = int(std::floor(w));
            const float a = Step(0, 1, u - i), b = Step(0, 1, w - j);
            v += amp * Mix(Mix(at(i, j), at(i + 1, j), a), Mix(at(i, j + 1), at(i + 1, j + 1), a), b), amp = 0.4f;
        }
        return v;
    }
    // The top of a stick: a dished disc of cast metal with four pips.
    inline void Metal(Ink& p, float x, float y, float r, float bright = 1)
    {
        const float d = std::hypot(x, y), up = std::clamp(y / r * 0.5f + 0.5f, 0.0f, 1.0f);
        Fill(p, kLine, In(d - r - 2.4f));
        float v = Mix(98, 122, up) + (Grain(x, y) - 0.5f) * 34;
        v = Mix(v, Mix(158, 84, up), Step(r * 0.80f, r * 0.92f, d));
        v *= bright;
        p.Over(v, v * 1.01f, v, In(d - r));
        for (int i = 0; i < 4; i++)
        {
            const float q = std::hypot(x - (i == 0 ? -0.68f : i == 1 ? 0.68f : 0) * r, y - (i == 2 ? -0.68f : i == 3 ? 0.68f : 0) * r);
            p.Over(46, 50, 46, In(q - r * 0.055f, 0.5f) * 0.9f);
        }
    }
    // An arrow head pointing up, its tip at top, down to foot.
    inline float ArrowUp(float x, float y, float top, float foot, float half)
    {
        return std::max(y - foot, (std::fabs(x) * (foot - top) - (y - top) * half) / std::hypot(foot - top, half));
    }
    // (x, y) turned so that `way` (^ v < >) is up.
    inline void Turn(char way, float x, float y, float& a, float& b)
    {
        a = way == '^' ? x : way == 'v' ? -x : way == '<' ? -y : y;
        b = way == '^' ? y : way == 'v' ? -y : way == '<' ? x : -x;
    }
    inline void Gold(Ink& p, float d, float up)
    {
        Fill(p, kLine, In(d - 2.0f));
        Fill(p, kGold, In(d), Mix(1.0f, 0.84f, up));
    }
    // A mouse in the plates' steel, the button meant in gold (0 left, 1 right, 2 the wheel, -1 none).
    inline void Mouse(Ink& p, float x, float y, float hy, int button)
    {
        const float hx = hy * 0.72f, split = -hy * 0.10f, line = std::max(0.8f, hy * 0.05f);
        const float d = RoundBox(x, y, hx, hy, hx * 0.92f);
        Plate(p, d, y / hy * 0.5f + 0.5f);
        const float inside = In(d + 0.3f), wheel = RoundBox(x, y + hy * 0.50f, hy * 0.13f, hy * 0.24f, hy * 0.13f);
        if (button == 0 || button == 1)
            Fill(p, kGold, inside * In(y - split) * In(button == 0 ? x : -x), Mix(1.0f, 0.9f, y / hy + 1));
        Fill(p, kLine, inside * std::max(In(std::fabs(y - split) - line), In(std::fabs(x) - line) * In(y - split)));
        Fill(p, kLine, In(wheel - line * 1.7f));
        Fill(p, button == 2 ? kGold : Colour{ 222, 229, 240 }, In(wheel));
    }

    // What the pad's button is on the keyboard or mouse; false: nothing.
    using Keys = std::function<bool(const char* pad, Label& label)>;

    // One key, or one mouse button, inside a box round (cx, cy).
    struct Cap { Label label; Mark mark; float cx, cy, hx, hy; };
    inline Cap MakeCap(const Label& l, float cx, float cy, float wide, float high)
    {
        Cap c{ l, {}, cx, cy, 0, high / 2 };
        if (l.kind == Label::Kind::Mouse)
            return c;
        const bool one = l.text.size() == 1, arrow = one && std::strchr("<>^v", l.text[0]);
        c.hx = one ? std::min(wide / 2, c.hy * 1.04f) : std::min(wide / 2, c.hy * (l.text.size() > 3 ? 1.75f : 1.5f));
        c.mark = Words(l.text, 2 * c.hx - high * 0.24f, arrow ? c.hy * 0.95f : one ? c.hy * 1.16f : c.hy * 0.96f);
        return c;
    }
    inline void DrawCap(Ink& p, const Cap& c, float x, float y)
    {
        x -= c.cx, y -= c.cy;
        if (c.label.kind == Label::Kind::Mouse)
            return Mouse(p, x, y, c.hy, c.label.mouseButton);
        Plate(p, RoundBox(x, y, c.hx, c.hy, c.hy * 0.28f), y / c.hy * 0.5f + 0.5f);
        Letters(p, c.mark, x, y, kLine);
    }

    inline bool Ends(const std::string& a, const char* end) { const size_t n = std::strlen(end); return a.size() >= n && !a.compare(a.size() - n, n, end); }

    // One symbol, kCell x kCell of the game's pixels.
    inline Canvas Draw(const std::string& pad, Style style, float scale, const Keys& keys)
    {
        const int side = int(kCell * scale + 0.5f);
        const bool ps = style == Style::PlayStation, right = pad[0] == 'R';
        const bool face = pad.size() == 1 && std::strchr("ABXY", pad[0]), dpad = pad.rfind("DPAD_", 0) == 0;
        const bool push = pad.size() == 2 && std::strchr("<>^v", pad[1]), press = Ends(pad, "THUMB");
        auto paint = [&](auto&& f) {   // from the middle of the box
            return Paint(side, side, scale, [&](float x, float y) { Ink p; f(p, x - kCell / 2, y - kCell / 2); return p; });
        };

        if (style == Style::Keyboard)
        {
            static const struct { char way; const char *arrow, *move; } kWays[] = {
                { '^', "DPAD_UP", "MOVE_UP" }, { 'v', "DPAD_DOWN", "MOVE_DOWN" }, { '<', "DPAD_LEFT", "MOVE_LEFT" }, { '>', "DPAD_RIGHT", "MOVE_RIGHT" } };
            std::vector<Cap> caps;
            char arrow = 0;
            auto cap = [&](const char* id, float cx, float cy, float wide, float high) {
                Label l;
                const bool ok = keys(id, l);
                if (ok)
                    caps.push_back(MakeCap(l, cx, cy, wide, l.kind == Label::Kind::Mouse && high > 36 ? high + 6 : high));
                return ok;
            };
            bool ok;
            if (pad == "DPAD_UD")
                ok = cap("DPAD_UP", 0, -14.5f, 46, 23) && cap("DPAD_DOWN", 0, 14.5f, 46, 23);
            else if (pad == "DPAD_LR")
                ok = cap("DPAD_LEFT", -14.8f, 0, 24, 25) && cap("DPAD_RIGHT", 14.8f, 0, 24, 25);
            else if (pad == "DPAD_ALL" || pad == "L")   // four keys as they lie: one over three
            {
                const bool move = pad == "L";
                auto id = [&](int i) { return move ? kWays[i].move : kWays[i].arrow; };
                ok = cap(id(0), 0, -9.8f, 16, 16) && cap(id(2), -20, 10, 16, 16) && cap(id(1), 0, 10, 16, 16) && cap(id(3), 20, 10, 16, 16);
            }
            else if (push && !right)
            {
                ok = false;
                for (auto& w : kWays)
                    if (w.way == pad[1])
                        ok = cap(w.move, 0, 0, 52, 40);
            }
            else if (push || pad == "R")   // looking
            {
                arrow = push ? pad[1] : 0;
                const float off = push ? 5.0f : 0.0f;
                ok = cap("LOOK", arrow == '<' ? off : arrow == '>' ? -off : 0, arrow == '^' ? off : arrow == 'v' ? -off : 0, 40, push ? 38 : 46);
            }
            else
                ok = cap(pad.c_str(), 0, 0, 56, 40);
            if (ok)
                return paint([&](Ink& p, float x, float y) {
                    for (auto& c : caps)
                        DrawCap(p, c, x, y);
                    if (arrow)
                    {
                        float a, b;
                        Turn(arrow, x, y, a, b);
                        Gold(p, ArrowUp(a, b, -28.5f, -18.5f, 11.5f), 0);
                    }
                });
        }
        if (face)
        {
            static const Colour kBall[] = { { 66, 172, 14 }, { 214, 22, 10 }, { 22, 106, 214 }, { 255, 172, 14 } };
            static const Colour kInk[] = { { 176, 236, 128 }, { 255, 74, 48 }, { 164, 208, 252 }, { 255, 232, 130 } };
            static const Colour kSign[] = { { 132, 176, 246 }, { 255, 84, 70 }, { 244, 144, 206 }, { 66, 222, 158 } };
            const int i = pad == "A" ? 0 : pad == "B" ? 1 : pad == "X" ? 2 : 3;
            const Mark m = ps ? Sign(pad[0], 11.6f) : Words(pad, 32, 25.0f);
            return paint([&](Ink& p, float x, float y) {
                Ball(p, x, y, 24, ps ? Colour{ 62, 66, 64 } : kBall[i]);
                Letters(p, m, x, y, ps ? kSign[i] : kInk[i], 1.3f, ps ? Colour{ 14, 22, 15 } : Colour{ kBall[i].r * 0.45f, kBall[i].g * 0.45f, kBall[i].b * 0.45f });
            });
        }
        if (dpad)
        {
            const std::string way = pad.substr(5);
            const bool on[4] = { way == "UP" || way == "UD" || way == "ALL", way == "DOWN" || way == "UD" || way == "ALL", way == "LEFT" || way == "LR" || way == "ALL", way == "RIGHT" || way == "LR" || way == "ALL" };
            return paint([&](Ink& p, float x, float y) {
                constexpr float r = 27.4f, half = 8.0f;
                const float d = std::hypot(x, y);
                Fill(p, kLine, In(d - r - 2.2f));
                const float g = (Grain(x, y) - 0.5f) * 16, well = Mix(74, 128, std::clamp(d / r, 0.0f, 1.0f)) * (y < 0 ? 0.86f : 1.0f) + g;
                p.Over(well, well * 1.02f, well, In(d - r));
                // The cross: raised, its arms widening to the middle.
                const float ax = std::fabs(x), ay = std::fabs(y);
                auto arm = [&](float along, float across) { return std::max(across - half - 5.0f * (1 - Step(2, 17, along)), along - r + 1.0f); };
                const float c = std::min(arm(ay, ax), arm(ax, ay));
                p.Over(40, 44, 40, In(c - 2.2f, 1.6f) * In(d - r) * 0.75f);
                const float light = std::clamp((x * 0.4f - y) / r, -1.0f, 1.0f);
                float v = 156 + g + light * 26 - 22 * (1 - Step(0, 11, d));
                v = Mix(v, light > 0 ? 226.0f : 104.0f, Step(-3.6f, -0.8f, c) * 0.75f);
                const float in = In(c, 0.8f) * In(d - r);
                p.Over(v, v * 1.01f, v, in);
                for (int i = 0; i < 4; i++)
                    if (on[i])
                    {
                        const float along = i == 0 ? -y : i == 1 ? y : i == 2 ? -x : x, across = i < 2 ? ax : ay;
                        const float k = Step(9.5f, 14.0f, along) * (across < half + 4.0f);
                        Fill(p, kGold, in * k, 0.80f + 0.24f * v / 200);
                    }
            });
        }
        if (pad == "L" || pad == "R" || press || push)
        {
            const Mark m = Words(std::string(1, pad[0]) + (press && ps ? "3" : ""), 26, push ? 15.5f : press ? 17.0f : 21.0f);
            return paint([&](Ink& p, float x, float y) {
                if (push)   // the arrow lies under the stick
                {
                    float a, b;
                    Turn(pad[1], x, y, a, b);
                    Gold(p, ArrowUp(a, b, -28.8f, -14.0f, 14.6f), 0);
                }
                Metal(p, x, y, push ? 18.4f : 23.4f);
                Letters(p, m, x, y - (press ? 4.5f : 0), { 255, 255, 255 }, 2.0f);
                if (press)   // pushed in: an arrow down onto it
                    Gold(p, std::max(ArrowUp(x, -y, 9.5f, 20.5f, 14.5f), std::hypot(x, y) - 21.5f), 0);
            });
        }
        if (pad == "START" || pad == "BACK")
        {
            const bool start = pad == "START";
            const Mark word = Words(ps ? (start ? "OPTIONS" : "SHARE") : pad, 55, 13.0f);
            return paint([&](Ink& p, float x, float y) {
                Letters(p, word, x - (y + 16) * -0.22f, y + 16, { 255, 255, 255 }, 1.9f);   // slanted, as the game writes it
                const float py = y - 12, d = RoundBox(x, py, 18.4f, 13.8f, 13.4f);
                Plate(p, d, py / 28 + 0.5f);
                float sign;
                if (ps)
                    sign = start ? std::min({ RoundBox(x, py + 5, 7.5f, 1.3f, 0.6f), RoundBox(x, py, 7.5f, 1.3f, 0.6f), RoundBox(x, py - 5, 7.5f, 1.3f, 0.6f) })
                                 : std::min(ArrowUp(x, py, -8.5f, -0.5f, 6.4f), RoundBox(x, py - 3.4f, 1.5f, 4.6f, 0.6f));
                else
                    sign = ArrowUp(py, start ? -x : x, -8.6f, 7.0f, 8.6f);
                Fill(p, kLine, In(sign));
            });
        }
        // Shoulder buttons and triggers
        const bool trigger = pad[1] == 'T';
        const std::string name = ps ? pad.substr(0, 1) + (trigger ? "2" : "1") : pad;
        const float hx = trigger ? 19.4f : 26.0f, hy = trigger ? 24.4f : 17.0f;
        const Mark m = Words(name, trigger ? 19 : 26, 21.0f);
        return paint([&](Ink& p, float x, float y) {
            const float q = right ? -x : x, up = y / hy * 0.5f + 0.5f;   // q: as the left one
            float d;
            if (trigger)
            {
                // From the side: hollow outside, its foot swept outwards.
                const float t = y / hy, left = -hx + 5.6f - 5.6f * t * t * (t > 0 ? 1.0f : 0.55f), rim = hx - 1.0f - 9.0f * std::pow(std::max(0.0f, t), 5.0f);
                const float o = std::max(left - q + 2, q - rim + 2), e = std::fabs(y) - hy + 2;
                d = std::min(std::max(o, e), 0.0f) + std::hypot(std::max(o, 0.0f), std::max(e, 0.0f)) - 2;
            }
            else
            {
                d = RoundBox(x, y, hx, hy, 1.6f);
                const float ex = 22, ey = 2 * hy - 3;   // the outer shoulder: a quarter of an oval
                if (q < -hx + ex && y < -hy + ey)
                    d = std::max(d, (std::hypot((q + hx - ex) / ex, (y + hy - ey) / ey) - 1) * ex);
            }
            Plate(p, d, up);
            Letters(p, m, x - (right ? -1.0f : 1.0f) * (trigger ? 1.6f : 3.0f), y, kLine);
        });
    }

    // The whole picture for the style in use. game: the game's own (kSide x kSide).
    inline Canvas DrawSheet(Style style, int scale, const std::vector<Rgba>& game, const Keys& keys)
    {
        Canvas out = Enlarge(game, kSide, kSide, scale);
        for (size_t i = 0; i < std::size(kButtons); i++)
        {
            if (!*kButtons[i])
                continue;
            const Canvas c = Draw(kButtons[i], style, float(scale), keys);
            const size_t left = i % 8 * kCell * scale, top = i / 8 * kCell * scale;
            for (int y = 0; y < c.h; y++)
                std::memcpy(&out.px[((top + y) * out.w + left) * 4], &c.px[size_t(y) * c.w * 4], size_t(c.w) * 4);
        }
        return out;
    }

    // A button for the F1 menu, h pixels high: "X" (cross), "O" (circle), "A", "B", or a key with
    // its name ("L1", "LB", "F1").
    inline Canvas ForMenu(const char* name, int h)
    {
        if (!name[1])
        {
            const bool ps = *name == 'X' || *name == 'O';
            return Draw(*name == 'X' ? "A" : *name == 'O' ? "B" : name, ps ? Style::PlayStation : Style::Xbox, h / 64.0f, {});
        }
        const Mark m = Words(name, 48, 22);
        return Paint(h * 5 / 4, h, h / 64.0f, [&](float x, float y) {
            Ink p;
            x -= 40, y -= 32;
            Plate(p, RoundBox(x, y, 34, 20, 5), y / 40 + 0.5f);
            Letters(p, m, x, y, kLine);
            return p;
        });
    }
}
