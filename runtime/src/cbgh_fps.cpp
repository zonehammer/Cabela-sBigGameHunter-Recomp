// Cabela's Big Game Hunter: frame rate and game speed.
//
// The main loop (sub_823C6860, once round) takes the time since the last round from the
// console's millisecond counter and hands it to sub_823C7408, which works out the step
// (sub_823C6F38: limited to 0..1000 ms, times the game's own time scale, in seconds at
// +544 of the main object) and then asks sub_823CEFC0 whether a picture is due.
//
// 1. sub_823CEFC0 holds the game to the "most pictures a second" setting (the console
//    variable the object at 82D5FC70 keeps at +7748, 100 as shipped) by going round
//    the main loop again and again until enough time has passed: a whole core busy, and
//    never more than 100 FPS. Our own vblank decides the rate, so the setting is 0 (none).
// 2. Whole milliseconds are too coarse above 60 FPS (8 or 9 for 8.33), so everything moves
//    a little unevenly. The step comes from an exact clock instead.
//
// CBGH_NO_FPS_UNLOCK=1 leaves both as the game has them, CBGH_OLD_CLOCK=1 only the second.
#include "game.h"
#if GAME_CBGH
#include "log.h"
#include "options.h"
#include "os.h"

#include "ppc_context.h"

#include <atomic>
#include <cstdlib>
#include <cstring>

extern "C" void __imp__sub_823CEFC0(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_823C6F38(PPCContext& ctx, uint8_t* base);

namespace cbgh::cheats { void RunCommands(PPCContext ctx, uint8_t* base); }

namespace
{
    std::atomic<double> s_gameSeconds{ 0 }, s_realSeconds{ 0 };

    bool Unlock()
    {
        static const bool on = std::getenv("CBGH_NO_FPS_UNLOCK") == nullptr;
        return on;
    }
}

namespace cbgh::options
{
    double GameSpeed()
    {
        double game = s_gameSeconds.exchange(0), real = s_realSeconds.exchange(0);
        return real > 0 ? game / real : 0;
    }
}

PPC_FUNC(sub_823CEFC0)
{
    constexpr uint32_t kSystem = 0x82D5FC70, kMaxFps = 7748;
    if (uint32_t system = PPC_LOAD_U32(kSystem); system && Unlock())
    {
        // A console variable: +40 its float's address (0 when it is a whole number), +28 the number.
        uint32_t cvar = PPC_LOAD_U32(system + kMaxFps);
        uint32_t at = cvar ? PPC_LOAD_U32(cvar + 40) : 0;
        if (cvar && !at)
            at = cvar + 28;
        if (at && PPC_LOAD_U32(at))
        {
            static std::atomic<int> logged{ 0 };
            if (logged.fetch_add(1) < 4)
                cbgh::Log("Frame rate: the game's own limit (0x%08X) is off", PPC_LOAD_U32(at));
            PPC_STORE_U32(at, 0);
        }
    }
    __imp__sub_823CEFC0(ctx, base);
}

PPC_FUNC(sub_823C6F38)
{
    cbgh::cheats::RunCommands(ctx, base);
    static uint64_t last = 0;   // game thread only
    static const bool exact = Unlock() && std::getenv("CBGH_OLD_CLOCK") == nullptr;
    uint32_t object = ctx.r3.u32;
    uint64_t now = cbgh::os::MonotonicNs();
    double ms = last ? double(now - last) / 1e6 : 0, asked = ctx.f1.f64;
    last = now;
    // Only where the two clocks tell the same time: after a load the game sets its own back.
    if (exact && ms > 0 && asked >= 0 && asked < 1000 && ms - asked < 3 && asked - ms < 3)
        ctx.f1.f64 = double(float(ms));
    __imp__sub_823C6F38(ctx, base);
    uint32_t bits = PPC_LOAD_U32(object + 544);
    float step;
    std::memcpy(&step, &bits, sizeof(step));
    if (ms > 0 && ms < 1000)
    {
        s_gameSeconds = s_gameSeconds + double(step);
        s_realSeconds = s_realSeconds + ms / 1000;
    }
}
#endif
