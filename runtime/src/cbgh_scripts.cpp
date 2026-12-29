// Cabela's Big Game Hunter: the game's own Lua scripts and menu files, changed as they load.
//
// Every text, menu resource, weather and sound definition is Lua source that goes through
// luaL_loadbuffer (sub_822136B8: state, text, size, name). What we change is found by its words and
// replaced in a copy; the disc's files stay as they are, and a text that isn't there is left alone.
//   Wording: the game's messages name the Xbox 360, its memory units and storage devices.
//   Menus:   the compiled ones (read by sub_82245230 and its like) hold their texts in one block,
//            so a text there is only replaced by one of the same length.
// The question for a storage device is skipped: the one there is is chosen from the start.
//
// CBGH_NO_DATA_PATCH=1 leaves everything as on the disc, CBGH_DUMP_SCRIPTS=<folder> writes each
// script down.
#include "game.h"
#if GAME_CBGH
#include "log.h"
#include "memory.h"
#include "ppc_context.h"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <set>
#include <string>
#include <string_view>

extern "C" void __imp__sub_822136B8(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_82245230(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_82245C60(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_82246F20(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_82247988(PPCContext& ctx, uint8_t* base);

namespace
{
    struct Edit { const char *from, *to; };

    // In this order: whole messages first, then what is left of the words.
    constexpr Edit kWording[] = {
        { " Please don't turn off your Xbox 360 console.", " Please don't close the game." },
        { "Please reconnect the Xbox 360 Controller and press", "Please reconnect the controller and press" },
        { " No Memory Unit present. Select another Storage Device or reinsert the Memory Unit and try again.", " The save folder can't be used. Check the disk and try again." },
        { "You have not signed in with a Gamer Profile. In order to save your progress and earn Achievements you must be signed in to a Gamer Profile.", "There is no player profile. Progress and achievements can't be saved without one." },
        { "Warning. You have not signed-in with a Gamer Profile and your progress will be lost. To save your progress and earn Achievements, press the Xbox Guide button and Sign-In.", "Warning. There is no player profile and your progress will be lost." },
        { "Warning. To load a saved game you must first press the Xbox Guide button and Sign-in.\\nPress {s:B1} to continue without signing in.", "Warning. There is no player profile, so no saved game can be loaded.\\nPress {s:B1} to continue." },
        { "Warning. No Storage Device Selected. A Storage Device must be selected in order to save progress.", "Warning. The save folder must be checked before progress can be saved." },
        { "Warning. No Storage Device Selected. A Storage Device must be selected in order to load progress.", "Warning. The save folder must be checked before a game can be loaded." },
        { "Warning. The selected Storage Device is unavailable.", "Warning. The save folder can't be used." },
        { "Warning. Your Storage Device doesn't have enough free space", "Warning. Your disk doesn't have enough free space" },
        { " Do not remove any XBOX 360 MEMORY UNIT while is being used.", " Please don't close the game while it saves." },
        { "{p}Select Storage Device{~p}", "{p}Check Save Folder{~p}" },
        { "{p}Sign In{~p}", "{p}Continue{~p}" },
        { "You haven't downloaded any additional content from the Xbox LIVE Marketplace.", "You haven't added any extra content." },
        { "Xbox LIVE Marketplace", "Extra Content" },
    };

    bool Off()
    {
        static const bool off = std::getenv("CBGH_NO_DATA_PATCH") != nullptr;
        return off;
    }

    bool Replace(std::string& text, const char* from, const char* to)
    {
        bool found = false;
        const size_t n = std::strlen(from), m = std::strlen(to);
        for (size_t at = 0; (at = text.find(from, at)) != std::string::npos; at += m, found = true)
            text.replace(at, n, to);
        return found;
    }

    // The texts in a compiled menu file.
    void PatchMenu(char* data, size_t size)
    {
        static const Edit kSame[] = { { "{s:b4} change Storage Device", "                            " } };
        for (auto& e : kSame)
        {
            const size_t n = std::strlen(e.from);
            std::string_view all(data, size);
            int count = 0;
            for (size_t at = 0; (at = all.find(e.from, at)) != std::string_view::npos; at += n, count++)
                std::memcpy(data + at, e.to, n);
            if (count)
                cbgh::Log("Menus: \"%s\" taken out in %d places", e.from, count);
        }
    }

    // A reader: (stream, buffer, size), answers how much came.
    void Read(PPCContext& ctx, uint8_t* base, void (*original)(PPCContext&, uint8_t*), int which)
    {
        const uint32_t buffer = ctx.r4.u32, size = ctx.r5.u32;
        original(ctx, base);
        static const bool trace = std::getenv("CBGH_TRACE_READS") != nullptr;
        if (trace && size > 20000)
            cbgh::Log("Reader %d: %u bytes at %08X, answer %d", which, size, buffer, ctx.r3.s32);
        if (size > 20000 && size < 4000000 && buffer && !Off())
            PatchMenu(reinterpret_cast<char*>(base + buffer), size);
    }
}

PPC_FUNC(sub_82245230) { Read(ctx, base, __imp__sub_82245230, 1); }
PPC_FUNC(sub_82245C60) { Read(ctx, base, __imp__sub_82245C60, 2); }
PPC_FUNC(sub_82246F20) { Read(ctx, base, __imp__sub_82246F20, 3); }
PPC_FUNC(sub_82247988) { Read(ctx, base, __imp__sub_82247988, 4); }

PPC_FUNC(sub_822136B8)
{
    const char* source = reinterpret_cast<const char*>(base + ctx.r4.u32);
    const size_t size = ctx.r5.u32;

    if (const char* dump = std::getenv("CBGH_DUMP_SCRIPTS"))
    {
        static std::mutex lock;
        static std::set<size_t> seen;
        std::lock_guard guard(lock);
        if (seen.insert(std::hash<std::string>()(std::string(source, size))).second)
        {
            char path[512];
            std::snprintf(path, sizeof(path), "%s/%04zu.txt", dump, seen.size());
            if (FILE* f = std::fopen(path, "wb"))
                std::fwrite(source, 1, size, f), std::fclose(f);
        }
    }

    if (Off())
        return __imp__sub_822136B8(ctx, base);

    // The storage device chosen in the game's save code: 0 = none yet, 1 = ours (content.cpp).
    constexpr uint32_t kChosenDevice = 0x82D5FBFC;
    if (!PPC_LOAD_U32(kChosenDevice))
        PPC_STORE_U32(kChosenDevice, 1);

    std::string text(source, size);
    int changed = 0;
    for (auto& e : kWording)
        changed += Replace(text, e.from, e.to);
    if (!changed)
        return __imp__sub_822136B8(ctx, base);

    const uint32_t copy = cbgh::SystemAlloc(uint32_t(text.size() + 1));
    if (!copy)
        return __imp__sub_822136B8(ctx, base);
    std::memcpy(base + copy, text.c_str(), text.size() + 1);
    cbgh::Log("Scripts: %d changes in a text of %zu bytes", changed, size);
    ctx.r4.u64 = copy;
    ctx.r5.u64 = text.size();
    __imp__sub_822136B8(ctx, base);
    cbgh::SystemFree(copy);
}
#endif
