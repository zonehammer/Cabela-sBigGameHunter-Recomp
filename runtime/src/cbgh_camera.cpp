// Cabela's Big Game Hunter: the mouse turning the view 1:1, the field of view and ultrawide.
//
// sub_829C9660 makes each frame's command from the controller: how far to tilt (+0) and turn (+4)
// the view, in degrees, after the stick's curve and the player's sensitivity. The mouse is added to
// what it answers, so limits (trees, stands, mounted guns) still hold, and nothing speeds it up.
//
// sub_829D4348 sets up the picture's camera once a frame and hands its angle, in degrees from top to
// bottom (37.5 in play, 62 across), to sub_82194290 (view, angle, height, width: 0.5625 to 1), which
// also works out what is worth drawing.
// Other views (the map, shadows, reflections) come from other places and stay as they are.
// CBGH_CAMERA_LOG=1 logs both.
#include "game.h"
#if GAME_CBGH
#include "gpu/renderer.h"
#include "input.h"
#include "log.h"
#include "options.h"
#include "ppc_context.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>

namespace cbgh::cheats
{
    void Tick(PPCContext& ctx, uint8_t* base);
    bool AimTarget(uint8_t* base, const float eye[3], float at[3]);
}

using namespace cbgh;

namespace
{
    constexpr double kDeg = 3.14159265358979 / 180;
    constexpr uint32_t kPlayCamera = 0x829D46A0;   // where sub_829D4348 calls from
    constexpr double kPlayAngle = 37.5;            // the game's own in play
    double s_asked = kPlayAngle;                   // what the game last asked for

    double Half(double degrees) { return std::tan(degrees * kDeg / 2); }
    float LoadF(uint8_t* base, uint32_t a) { uint32_t u = PPC_LOAD_U32(a); float f; std::memcpy(&f, &u, 4); return f; }
    void StoreF(uint8_t* base, uint32_t a, float f) { uint32_t u; std::memcpy(&u, &f, 4); PPC_STORE_U32(a, u); }
    float s_eye[3], s_forward[3] = { 1, 0, 0 };    // of the play camera, for the tests' aim
    bool LogOn()
    {
        static const bool on = std::getenv("CBGH_CAMERA_LOG") != nullptr;
        return on;
    }
}

extern "C" void __imp__sub_829C9660(PPCContext& ctx, uint8_t* base);
PPC_FUNC(sub_829C9660)
{
    const uint32_t command = ctx.r3.u32;
    __imp__sub_829C9660(ctx, base);
    PPCContext after = ctx;
    cheats::Tick(after, base);
    if (LogOn())   // does the hunter move on every frame while walking?
    {
        static float s_was[3];
        static int s_frames = 0, s_moved = 0;
        const uint32_t players = PPC_LOAD_U32(0x82D5F620), player = players ? PPC_LOAD_U32(players + 4) : 0;
        if (player)
        {
            const float x = LoadF(base, player + 232), z = LoadF(base, player + 240);
            s_moved += x != s_was[0] || z != s_was[2];
            s_was[0] = x, s_was[2] = z;
            if (++s_frames == 60)
                Log("Hunter: moved on %d of 60 frames, now at %.2f %.2f", s_moved, x, z), s_frames = s_moved = 0;
        }
    }
    if (float at[3]; cheats::AimTarget(base, s_eye, at))   // tests only
    {
        const double x = at[0] - s_eye[0], y = at[1] - s_eye[1], z = at[2] - s_eye[2];
        const double turn = std::remainder(std::atan2(z, x) - std::atan2(s_forward[2], s_forward[0]), 2 * 180 * kDeg) / kDeg;
        const double tilt = (std::atan2(y, std::hypot(x, z)) - std::asin(std::clamp(double(s_forward[1]), -1.0, 1.0))) / kDeg;
        StoreF(base, command, float(-tilt * 0.3));
        StoreF(base, command + 4, float(-turn * 0.3));
    }
    if (LogOn() && std::abs(LoadF(base, command + 4)) > 0.2f)
        Log("Turn before the mouse: %+.3f deg", LoadF(base, command + 4));
    double dx = 0, dy = 0;
    if (!options::MouseAim() || !options::MouseNative() || !TakeLookDelta(dx, dy) || (!dx && !dy))
        return;
    // Sensitivity 100: 0.035 degrees per mouse count; less when zoomed in, so that the same
    // movement covers the same distance on the screen.
    const double zoom = std::min(1.0, Half(std::max(s_asked, 1.0)) / Half(kPlayAngle));
    const double k = options::MouseSensitivity() / 100.0 * 0.035 * zoom;
    const float tilt = LoadF(base, command), turn = LoadF(base, command + 4);
    StoreF(base, command, float(tilt + dy * k * (options::MouseInvertY() ? -1 : 1)));
    StoreF(base, command + 4, float(turn + dx * k));   // a positive turn is to the right, as with the stick
    static bool s_said = false;
    if (!s_said)
        s_said = true, Log("Mouse: turns the view directly");
    if (LogOn())
        Log("Mouse: %+.0f %+.0f -> tilt %+.3f turn %+.3f deg (view %.1f)", dx, dy, LoadF(base, command) - tilt, LoadF(base, command + 4) - turn, s_asked);
}

extern "C" void __imp__sub_82194290(PPCContext& ctx, uint8_t* base);
PPC_FUNC(sub_82194290)
{
    const uint32_t from = uint32_t(ctx.lr), view = ctx.r3.u32;
    if (LogOn())
    {
        static std::map<uint32_t, int> s_seen;
        const int now = int(ctx.f1.f64 * 2);
        if (auto it = s_seen.find(from); it == s_seen.end() || it->second != now)
        {
            s_seen[from] = now;
            Log("View: from %08X, angle %.2f, shape %.4f %.4f, sides %.3f %.3f %.3f %.3f", from, ctx.f1.f64, ctx.f2.f64, ctx.f3.f64,
                LoadF(base, view + 212), LoadF(base, view + 216), LoadF(base, view + 248), LoadF(base, view + 252));
        }
        static auto s_last = std::chrono::steady_clock::now();
        if (from == kPlayCamera && std::chrono::steady_clock::now() - s_last > std::chrono::milliseconds(500))
        {
            s_last = std::chrono::steady_clock::now();
            const uint32_t camera = PPC_LOAD_U32(0x82D5F75C);
            Log("Camera: at %.2f %.2f %.2f, looks %.2f %.2f, angle %.2f", LoadF(base, camera + 80), LoadF(base, camera + 84), LoadF(base, camera + 88),
                LoadF(base, camera + 92), LoadF(base, camera + 96), LoadF(base, camera + 104));
        }
    }
    if (from == kPlayCamera)
    {
        s_asked = ctx.f1.f64;
        if (s_asked > 1 && s_asked < 170)
        {
            // The field of view belongs to the play view, "view while aiming" to a zoomed one (a scope is
            // at 17 or less); while it zooms, from one to the other.
            const double open = std::clamp((s_asked - 17) / (kPlayAngle - 17), 0.0, 1.0);
            const double fov = Half(options::CameraFov()) / Half(options::kGameCameraFov), aim = options::AimView() / 100.0;
            const double scale = std::pow(fov, open) * std::pow(aim, 1 - open);
            if (scale != 1)
                ctx.f1.f64 = float(std::min(2 / kDeg * std::atan(Half(s_asked) * scale), 150.0));
        }
        // Ultrawide: the same height, more at the sides. The picture is shown stretched to the wider
        // shape. (A width above 1 instead puts the eye inside the ground: only the height will do.)
        renderer::NoteGameplayView();
        ctx.f2.f64 = float(ctx.f2.f64 / (renderer::DisplayAspect() / (16.0 / 9.0)));
    }
    __imp__sub_82194290(ctx, base);
    if (from == kPlayCamera)
        for (int i = 0; i < 3; i++)
            s_forward[i] = LoadF(base, view + 176 + i * 4), s_eye[i] = LoadF(base, view + 192 + i * 4);
}
#endif
