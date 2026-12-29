// Cabela's Big Game Hunter: cheats, all through switches the developers left in the program
// (their console variables; the console itself isn't there). Set on every frame of play.
//
// - No damage: godMode (82D5FB10); the player's damage function (sub_829BEA00) then takes nothing.
// - Endless ammo: mo_ammo (82D5F8E4); a shot takes nothing off the count (sub_82954208).
// - Unnoticed: stealthy (82D5F6B8); the player counts as fully hidden (sub_829B6870).
// - Endless hunter sense: full_senses (sub_829BD0B0).
// - Freeze animals: the switch behind freeze_animals (82D5F6CC).
// - All equipment: unlock_all_items (sub_823FA228), once each time it is turned on.
// - One-shot kills: the damage you do counts 1000 times. sub_823628B0 (victim, by whom, how) takes
//   it off the health at +412 of whoever is hit.
#include "game.h"
#if GAME_CBGH
#include "log.h"
#include "options.h"
#include "ppc_context.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace cbgh;

namespace
{
    constexpr uint32_t kPlayers = 0x82D5F620;   // -> +4: the player's own figure
    uint32_t Player(uint8_t* base)
    {
        const uint32_t p = PPC_LOAD_U32(kPlayers);
        return p ? PPC_LOAD_U32(p + 4) : 0;
    }

    // Holds a switch while the option is on and lets go once when it is turned off.
    struct Held
    {
        const char* name;
        uint32_t at;
        bool was = false;
        void Set(uint8_t* base, bool on)
        {
            if (on)
                PPC_STORE_U32(at, 1);
            else if (was)
                PPC_STORE_U32(at, 0);
            if (on != was)
                Log("Cheat: %s %s", name, on ? "on" : "off");
            was = on;
        }
    };
}

extern "C" void __imp__sub_829BD0B0(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_823FA228(PPCContext& ctx, uint8_t* base);

extern "C" void __imp__sub_823FA1C0(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_829C4CC0(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_8299C100(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_829878B0(PPCContext& ctx, uint8_t* base);

namespace cbgh::cheats
{
    // For tests: CBGH_COMMANDS="20:startmission r5c1$mission0$0;60:go_to_animal 0;90:endMissionSuccess"
    // runs the developers' console commands so many seconds after the start. From the main loop.
    void RunCommands(PPCContext ctx, uint8_t* base)
    {
        static const char* s_next = std::getenv("CBGH_COMMANDS");
        static const auto s_start = std::chrono::steady_clock::now();
        if (!s_next || !*s_next)
            return;
        char name[32] = {}, value[64] = {};
        int second = 0;
        if (std::sscanf(s_next, "%d:%31[^ ;] %63[^;]", &second, name, value) < 2 || std::chrono::steady_clock::now() - s_start < std::chrono::seconds(second))
            return;
        s_next = std::strchr(s_next, ';');
        s_next = s_next ? s_next + 1 : "";
        Log("Command: %s %s", name, value);
        ctx.r1.u64 -= 0x200;
        const uint32_t text = ctx.r1.u32 + 0x100;
        std::memcpy(base + text, value, sizeof(value));
        ctx.r3.u64 = value[0] >= '0' && value[0] <= '9' ? uint64_t(std::atoi(value)) : text;
        if (!std::strcmp(name, "startmission")) __imp__sub_823FA1C0(ctx, base);
        else if (!std::strcmp(name, "go_to_animal")) __imp__sub_829C4CC0(ctx, base);
        else if (!std::strcmp(name, "endMissionSuccess")) __imp__sub_8299C100(ctx, base);
        else if (!std::strcmp(name, "weather")) __imp__sub_829878B0(ctx, base);
    }


    // From sub_829C9660 (cbgh_camera.cpp), with a copy of its registers.
    void Tick(PPCContext& ctx, uint8_t* base)
    {
        static Held god{ "no damage", 0x82D5FB10 }, ammo{ "endless ammo", 0x82D5F8E4 }, unnoticed{ "unnoticed", 0x82D5F6B8 },
                    freeze{ "animals frozen", 0x82D5F6CC };
        god.Set(base, options::GodMode());
        ammo.Set(base, options::InfiniteAmmo());
        unnoticed.Set(base, options::Unnoticed());
        freeze.Set(base, options::FreezeAnimals());

        static bool s_sense = false, s_items = false;
        if (const bool on = options::HunterSense(); on || s_sense)
        {
            ctx.r3.s64 = on;
            ctx.r1.u64 -= 0x100;
            __imp__sub_829BD0B0(ctx, base);
            ctx.r1.u64 += 0x100;
            if (on != s_sense)
                Log("Cheat: endless hunter sense %s", on ? "on" : "off");
            s_sense = on;
        }
        if (const bool on = options::UnlockItems(); on != s_items)
        {
            s_items = on;
            if (on)
            {
                ctx.r1.u64 -= 0x100;
                __imp__sub_823FA228(ctx, base);
                Log("Cheat: all equipment unlocked");
            }
        }
    }
}

extern "C" void __imp__sub_823628B0(PPCContext& ctx, uint8_t* base);
PPC_FUNC(sub_823628B0)
{
    const uint32_t victim = ctx.r3.u32, by = ctx.r4.u32, player = Player(base);
    static const bool trace = std::getenv("CBGH_TRACE_HEALTH") != nullptr;
    float health;
    const uint32_t bits = PPC_LOAD_U32(victim + 412);
    std::memcpy(&health, &bits, 4);
    if (options::OneHitKills() && player && victim != player && by == player)
    {
        ctx.f1.f64 = float(ctx.f1.f64 * 1000);
        static bool s_said = false;
        if (!s_said)
            s_said = true, Log("Cheat: one-shot kills on");
    }
    if (trace)
        Log("Health: %08X (you are %08X) hit by %08X for %.1f, had %.1f, from %08X", victim, player, by, ctx.f1.f64, health, uint32_t(ctx.lr));
    __imp__sub_823628B0(ctx, base);
}
#endif
