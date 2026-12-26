#pragma once
// PS4-inspired HUD option for Shadow of the Colossus (SCUS-97472).
//
// playerlifebar_script (0x013F93D8) is the sub-thread that draws the original
// player life bar, grip ring and their flashes (Celosia names:
// docs/u3.md). With the PS4 HUD selected, the host draws the replacement bars
// (runtime/ps4_hud.h) and this hook returns before the original script draws,
// so both HUDs never overlap. The weapon icon (spriteselweapon), boss bar and
// menus are separate scripts and stay untouched. Selecting Original runs the
// script again exactly as before.

#include "ps2_runtime.h"
#include "ps2_runtime_macros.h"
#include "runtime/host_menu.h"

namespace sotc_ps4_hud
{
#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__))
    constexpr uint32_t kPlayerLifebarScript = 0x013F93D8u;

    inline PS2Runtime::RecompiledFunction g_lifebarScript = nullptr;

    inline bool enabled()
    {
        return hostmenu::settings().hudStyle.load(std::memory_order_relaxed) == hostmenu::kHudPs4;
    }

    inline void lifebarScriptHook(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        if (enabled())
        {
            // Same as the script's return: hand control back to its caller.
            SET_GPR_U32(ctx, 2, 0u);
            ctx->pc = GPR_U32(ctx, 31);
            return;
        }
        g_lifebarScript(rdram, ctx, runtime);
    }

    inline void install(PS2Runtime &runtime)
    {
        hostmenu::settings().ps4HudAvailable.store(false, std::memory_order_relaxed);
        if (!runtime.hasFunction(kPlayerLifebarScript))
            return;
        g_lifebarScript = runtime.lookupFunction(kPlayerLifebarScript);
        runtime.registerFunction(kPlayerLifebarScript, lifebarScriptHook);
        hostmenu::settings().ps4HudAvailable.store(true, std::memory_order_relaxed);
    }
#else
    inline void install(PS2Runtime &) {}
#endif
}
