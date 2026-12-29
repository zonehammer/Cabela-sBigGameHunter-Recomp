// Cabela's Big Game Hunter: how strong the game's own effects are (100 = as designed, untouched).
//
// Every effect after the scene hands its strength to a shader value of its own, from the level's
// settings. Each is scaled only while that function runs:
// - Motion blur: sub_821C32C0, a whole number from 0 to 255.
// - Distance blur: sub_821C2D98, focus and range; a longer range blurs later and less.
// - Glow: sub_829793A8, the colour the bright parts are added with.
// CBGH_EFFECTS_LOG=1 logs the level's own values.
#include "game.h"
#if GAME_CBGH
#include "log.h"
#include "options.h"
#include "ppc_context.h"

#include <cmath>
#include <cstdlib>
#include <cstring>

using namespace cbgh;

extern "C" void __imp__sub_821C32C0(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_821C2D98(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_829793A8(PPCContext& ctx, uint8_t* base);

namespace
{
    float LoadF(uint8_t* base, uint32_t a) { uint32_t u = PPC_LOAD_U32(a); float f; std::memcpy(&f, &u, 4); return f; }
    void StoreF(uint8_t* base, uint32_t a, float f) { uint32_t u; std::memcpy(&u, &f, 4); PPC_STORE_U32(a, u); }
    uint32_t Settings(uint8_t* base) { return PPC_LOAD_U32(PPC_LOAD_U32(PPC_LOAD_U32(0x82D5ED60) + 1956) + 4); }
    void Say(int which, const char* name, float a, float b, float c)
    {
        static const bool on = std::getenv("CBGH_EFFECTS_LOG") != nullptr;
        static float s_last[3][3] = { { -1 }, { -1 }, { -1 } };
        float* l = s_last[which];
        if (on && (std::fabs(l[0] - a) > 0.05f * std::fabs(a) || std::fabs(l[1] - b) > 0.05f * std::fabs(b) || std::fabs(l[2] - c) > 0.05f * std::fabs(c)))
            l[0] = a, l[1] = b, l[2] = c, Log("Effects: %s %.3f %.3f %.3f", name, a, b, c);
    }
}

PPC_FUNC(sub_821C32C0)
{
    const uint32_t at = Settings(base), own = PPC_LOAD_U32(at);
    Say(0, "motion blur", float(int32_t(own)), 0, 0);
    if (const int s = options::MotionStrength(); s < 100)
        PPC_STORE_U32(at, uint32_t(int32_t(own) * s / 100));
    __imp__sub_821C32C0(ctx, base);
    PPC_STORE_U32(at, own);
}

PPC_FUNC(sub_821C2D98)
{
    const uint32_t at = Settings(base);
    const float range = LoadF(base, at + 4);
    Say(1, "distance blur: focus, range", LoadF(base, at), range, 0);
    if (const int s = options::DofStrength(); s < 100)
        StoreF(base, at + 4, range * 100 / float(s < 1 ? 0.01 : s));
    __imp__sub_821C2D98(ctx, base);
    StoreF(base, at + 4, range);
}

PPC_FUNC(sub_829793A8)
{
    constexpr uint32_t kColour = 0x82D71A20;
    float own[4];
    for (int i = 0; i < 4; i++)
        own[i] = LoadF(base, kColour + i * 4);
    Say(2, "glow", own[0], own[1], own[2]);
    const int s = options::Bloom();
    for (int i = 0; i < 4 && s < 100; i++)
        StoreF(base, kColour + i * 4, own[i] * s / 100);
    __imp__sub_829793A8(ctx, base);
    for (int i = 0; i < 4; i++)
        StoreF(base, kColour + i * 4, own[i]);
}
#endif
