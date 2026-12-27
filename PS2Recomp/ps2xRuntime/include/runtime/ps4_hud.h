#pragma once
// PS4-inspired gameplay HUD for Shadow of the Colossus (SCUS-97472).
//
// The values come from the game's own globals:
//   0x011E3EE4 life, 0x011E3EE0 grip, 0x011E3EE8 attack charge (0..100: charged
//   sword stab, bow draw and charged jump, raised by updatePowerWork),
//   _gameFWorkChk (+0x01465B70) entry 11 maximum life and entry 12 maximum grip,
//   0x01466B90 colossus life (0..1) and 0x01466B98 its bar target (> 0 while a
//   colossus bar is in use).
// The drawing uses only raylib primitives and sits over the game picture,
// anchored to the picture's bottom-right corner like the 2018 remake:
// a yellow grip circle with a tail above the health bar, both with a lion
// medallion. While the attack charge builds, a white light fills the circle
// from its centre; it drains when the colossus dies. The colossus life bar
// sits at the top centre.

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>

#if defined(PS2X_DESKTOP_VIDEO)
#include "raylib.h"
#endif

namespace ps4hud
{
    constexpr uint32_t kRamSize = 0x02000000u;
    constexpr uint32_t kLifeAddress = 0x011E3EE4u;
    constexpr uint32_t kGripAddress = 0x011E3EE0u;
    constexpr uint32_t kChargeAddress = 0x011E3EE8u; // attack power, 0..100
    constexpr uint32_t kBossLifeAddress = 0x01466B90u; // colossus life, 0..1
    constexpr uint32_t kBossBarTargetAddress = 0x01466B98u; // boss bar target
    constexpr uint32_t kGameFWork = 0x01465B70u;
    constexpr uint32_t kTitleActive = 0x01466DB4u; // title menu, backdrop or options
    constexpr uint32_t kAttractMode = 0x01465E38u; // title attract mode
    constexpr uint32_t kActiveDemo = 0x01465AC0u; // active scripted cutscene / demo (bit 0)

    struct Gauges
    {
        float life = 0.0f, lifeMax = 0.0f;
        float grip = 0.0f, gripMax = 0.0f;
        float charge = 0.0f; // 0..100, strength of the charged stab, bow or jump
        float bossLife = 0.0f; // 0..1, life of the active colossus
        bool visible = false;
        bool bossVisible = false;
    };

    inline bool inRam(uint32_t address, uint32_t size)
    {
        return address >= 0x00100000u && (address & 3u) == 0u && address <= kRamSize - size;
    }

    inline uint32_t readU32(const uint8_t *ram, uint32_t address)
    {
        uint32_t value = 0;
        std::memcpy(&value, ram + address, sizeof(value));
        return value;
    }

    inline float readF32(const uint8_t *ram, uint32_t address)
    {
        float value = 0.0f;
        std::memcpy(&value, ram + address, sizeof(value));
        return value;
    }

    // The game stops updating the attack charge when the colossus dies (the
    // player control stops before resetAttackPower runs), so the last hit's
    // white light would stay in the grip circle after the battle. This filter
    // follows the game value and drains the shown charge when a colossus
    // fight ends; it reads the game value again once that one changes.
    inline float filteredCharge(float charge, bool bossAlive)
    {
        struct Filter
        {
            std::chrono::steady_clock::time_point last{};
            bool started = false;
            float game = -1.0f;
            float shown = 0.0f;
            bool draining = false;
            bool stale = false;
            bool bossFight = false;
        };
        static Filter filter;

        const auto now = std::chrono::steady_clock::now();
        float dt = 0.0f;
        if (filter.started)
            dt = std::clamp(std::chrono::duration<float>(now - filter.last).count(), 0.0f, 0.1f);
        filter.started = true;
        filter.last = now;

        if (charge != filter.game)
        {
            filter.game = charge;
            filter.draining = false;
            filter.stale = false;
            filter.shown = charge;
        }
        if (bossAlive)
            filter.bossFight = true;
        else if (filter.bossFight)
        {
            filter.bossFight = false;
            if (filter.shown > 0.0f)
                filter.draining = true;
        }
        if (filter.draining)
        {
            filter.shown = std::max(0.0f, filter.shown - dt * (100.0f / 1.5f)); // ~1.5 s
            if (filter.shown <= 0.0f)
            {
                filter.draining = false;
                filter.stale = true; // the game value is still the leftover
            }
        }
        if (filter.stale)
            filter.shown = 0.0f;
        return filter.shown;
    }

    // Reads the player's life and grip and checks that they belong to a live
    // gameplay frame (not the title, attract mode, or unloaded stage data).
    inline Gauges read(const uint8_t *ram)
    {
        Gauges g;
        if (!ram)
            return g;
        if (readU32(ram, kTitleActive) != 0u || readU32(ram, kAttractMode) != 0u)
            return g;
        const bool inCutscene = (readU32(ram, kActiveDemo) & 1u) != 0u;
        const uint32_t maxima = readU32(ram, kGameFWork);
        if (!inRam(maxima, 13u * sizeof(float)))
            return g;

        g.life = readF32(ram, kLifeAddress);
        g.grip = readF32(ram, kGripAddress);
        g.charge = readF32(ram, kChargeAddress);
        if (!std::isfinite(g.charge) || g.charge < 0.0f || g.charge > 100.0f)
            g.charge = 0.0f;
        const float bossLife = readF32(ram, kBossLifeAddress);
        const float bossTarget = readF32(ram, kBossBarTargetAddress);
        const bool bossOk = std::isfinite(bossLife) && std::isfinite(bossTarget) &&
                            bossTarget > 0.0f && bossTarget <= 2.0f &&
                            bossLife >= 0.0f && bossLife <= 1.0f + 1e-3f;
        g.bossLife = bossOk ? std::clamp(bossLife, 0.0f, 1.0f) : 0.0f;
        if (inCutscene)
        {
            // Scripted cutscenes freeze the attack charge at its last value,
            // so the grip circle would stay full. Drop it while a demo runs.
            g.charge = 0.0f;
            g.bossVisible = false;
        }
        else
            g.bossVisible = bossOk && g.bossLife > 0.0005f;
        g.charge = filteredCharge(g.charge, g.bossVisible);
        g.lifeMax = readF32(ram, maxima + 11u * sizeof(float));
        g.gripMax = readF32(ram, maxima + 12u * sizeof(float));

        const bool finite = std::isfinite(g.life) && std::isfinite(g.grip) &&
                            std::isfinite(g.lifeMax) && std::isfinite(g.gripMax);
        const bool lifeOk = finite && g.lifeMax > 0.0f && g.lifeMax <= 570.0f &&
                            g.life > 0.0f && g.life <= g.lifeMax + 0.5f;
        const bool gripOk = finite && g.gripMax >= 100.0f && g.gripMax <= 700.0f &&
                            g.grip >= 0.0f && g.grip <= g.gripMax + 0.5f;
        g.visible = lifeOk && gripOk;
        return g;
    }

#if defined(PS2X_DESKTOP_VIDEO)
    // ---- Drawing ----------------------------------------------------------

    inline Color withAlpha(Color c, int alpha)
    {
        c.a = static_cast<unsigned char>(std::clamp(alpha, 0, 255));
        return c;
    }

    inline Color mix(Color a, Color b, float t)
    {
        t = std::clamp(t, 0.0f, 1.0f);
        return Color{
            static_cast<unsigned char>(std::lround(a.r + (b.r - a.r) * t)),
            static_cast<unsigned char>(std::lround(a.g + (b.g - a.g) * t)),
            static_cast<unsigned char>(std::lround(a.b + (b.b - a.b) * t)),
            static_cast<unsigned char>(std::lround(a.a + (b.a - a.a) * t))};
    }

    // A horizontal capsule (rounded ends) from x to x + width.
    inline void capsule(float x, float y, float width, float height, Color color)
    {
        if (width <= 0.0f || height <= 0.0f)
            return;
        const float radius = height * 0.5f;
        if (width <= height)
        {
            DrawCircleV({x + width * 0.5f, y + radius}, width * 0.5f, color);
            return;
        }
        DrawRectangleRec({x + radius, y, width - height, height}, color);
        DrawCircleV({x + radius, y + radius}, radius, color);
        DrawCircleV({x + width - radius, y + radius}, radius, color);
    }

    inline void healthBar(float x, float y, float width, float height, float fraction,
                          Color frame, Color track, Color fill, Color highlight, float lowPulse)
    {
        const float radius = height * 0.5f;
        const float border = std::max(1.0f, height * 0.20f);
        // Soft shadow and gold frame.
        capsule(x - border * 0.5f, y - border * 0.5f + height * 0.18f, width + border, height + border,
                Color{0, 0, 0, 110});
        capsule(x - border, y - border, width + border * 2.0f, height + border * 2.0f, frame);
        capsule(x, y, width, height, track);

        // Fill is clipped to the track's rounded shape.
        const float fillWidth = width * std::clamp(fraction, 0.0f, 1.0f);
        if (fillWidth > 0.25f)
        {
            BeginScissorMode(static_cast<int>(std::floor(x)), static_cast<int>(std::floor(y)),
                             static_cast<int>(std::ceil(fillWidth)), static_cast<int>(std::ceil(height)));
            capsule(x, y, width, height, fill);
            if (lowPulse > 0.0f)
            {
                const Color glow = mix(fill, Color{255, 214, 176, 255}, 0.55f);
                capsule(x, y, width, height, withAlpha(glow, static_cast<int>(70.0f * lowPulse)));
            }
            EndScissorMode();
            // Thin highlight along the top of the fill.
            const float inset = radius * 0.55f;
            if (fillWidth > inset * 2.0f)
                DrawRectangleRec({x + inset, y + height * 0.22f, fillWidth - inset * 2.0f, height * 0.18f}, highlight);
        }
    }

    // A small lion head medallion: gold rim, dark field, amber mane and face.
    inline void lionIcon(float cx, float cy, float r, Color ring)
    {
        const Color mane{233, 178, 80, 255};
        const Color face{248, 210, 126, 255};
        const Color dark{32, 22, 16, 240};
        const Color light{255, 236, 190, 255};

        DrawCircleV({cx + r * 0.08f, cy + r * 0.16f}, r * 1.12f, Color{0, 0, 0, 110});
        DrawCircleV({cx, cy}, r, ring);
        DrawCircleV({cx, cy}, r * 0.84f, dark);
        // Mane: a ring of rounded tufts around the face.
        for (int i = 0; i < 12; i++)
        {
            const float a = static_cast<float>(i) * 6.2831853f / 12.0f;
            const float tuft = (i % 2 == 0) ? r * 0.60f : r * 0.54f;
            DrawCircleV({cx + std::cos(a) * tuft, cy + std::sin(a) * tuft}, r * 0.19f, mane);
        }
        // Ears, face, muzzle, eyes and nose.
        DrawCircleV({cx - r * 0.30f, cy - r * 0.42f}, r * 0.15f, face);
        DrawCircleV({cx + r * 0.30f, cy - r * 0.42f}, r * 0.15f, face);
        DrawCircleV({cx, cy + r * 0.02f}, r * 0.42f, face);
        DrawEllipse(static_cast<int>(cx), static_cast<int>(cy + r * 0.22f), r * 0.25f, r * 0.20f, light);
        DrawCircleV({cx - r * 0.16f, cy - r * 0.10f}, r * 0.08f, dark);
        DrawCircleV({cx + r * 0.16f, cy - r * 0.10f}, r * 0.08f, dark);
        DrawTriangle({cx - r * 0.09f, cy + r * 0.08f}, {cx + r * 0.09f, cy + r * 0.08f}, {cx, cy + r * 0.20f}, dark);
    }

    inline void gripGauge(float circleX, float circleY, float radius, float maxGrip, float fraction,
                          float charge, Color frame, Color track, Color fill)
    {
        // The tail is the maximum grip: it starts as a small circle and
        // extends to the left as the player's maximum grip grows.
        const float tailLength = 10.0f + 70.0f * std::clamp((maxGrip - 100.0f) / 600.0f, 0.0f, 1.0f);
        const float tailHeight = std::max(3.0f, radius * 0.55f);
        const float tailLeft = circleX - radius * 0.35f - tailLength;
        const float tailRight = circleX - radius * 0.20f;
        const float tailY = circleY - tailHeight * 0.5f;
        const float tailWidth = std::max(1.0f, tailRight - tailLeft);
        const float border = std::max(1.0f, radius * 0.16f);

        // Shadow, gold frame, dark track.
        capsule(tailLeft - border, tailY - border + radius * 0.16f, tailWidth + border * 2.0f, tailHeight + border * 2.0f,
                Color{0, 0, 0, 90});
        capsule(tailLeft - border, tailY - border, tailWidth + border * 2.0f, tailHeight + border * 2.0f, frame);
        capsule(tailLeft, tailY, tailWidth, tailHeight, track);
        const float fillWidth = tailWidth * std::clamp(fraction, 0.0f, 1.0f);
        if (fillWidth > 0.25f)
        {
            BeginScissorMode(static_cast<int>(std::floor(tailLeft)), static_cast<int>(std::floor(tailY)),
                             static_cast<int>(std::ceil(fillWidth)), static_cast<int>(std::ceil(tailHeight)));
            capsule(tailLeft, tailY, tailWidth, tailHeight, fill);
            EndScissorMode();
        }

        // Lion medallion at the left tip of the stamina bar.
        const float lionR = radius * 0.80f;
        lionIcon(tailLeft - lionR * 0.75f, circleY, lionR, frame);

        // Circle with the grip meter as a yellow arc.
        const Vector2 centre{circleX, circleY};
        DrawCircleV({centre.x + radius * 0.10f, centre.y + radius * 0.14f}, radius + border * 1.3f, Color{0, 0, 0, 105});
        DrawCircleV(centre, radius + border * 1.2f, frame);
        DrawCircleV(centre, radius, track);
        if (fraction > 0.002f)
            DrawRing(centre, radius * 0.58f, radius * 0.94f, -90.0f, -90.0f + 360.0f * std::clamp(fraction, 0.0f, 1.0f),
                     48, fill);
        else
            DrawRing(centre, radius * 0.58f, radius * 0.94f, 0.0f, 360.0f, 48, withAlpha(track, 255));
        // Centre disc and a small highlight.
        DrawCircleV(centre, radius * 0.56f, Color{22, 18, 16, 215});
        DrawCircleSector(centre, radius * 0.42f, 200.0f, 260.0f, 12, Color{255, 255, 255, 38});

        // Attack charge: white light grows from the centre until it fills the
        // circle, like the original gauge. At full charge it pulses.
        if (charge > 0.001f)
        {
            const float c = std::clamp(charge, 0.0f, 1.0f);
            const float chargeRadius = radius * 0.94f * c;
            if (chargeRadius > 0.5f)
            {
                DrawCircleV(centre, chargeRadius, Color{255, 250, 232, 110});
                DrawCircleV(centre, chargeRadius * 0.72f, Color{255, 252, 240, 150});
            }
            if (c >= 0.995f)
            {
                const float pulse = 0.5f + 0.5f * std::sin(static_cast<float>(GetTime()) * 9.0f);
                DrawRing(centre, radius * 0.58f, radius * 0.94f, 0.0f, 360.0f, 48,
                         Color{255, 252, 235, static_cast<unsigned char>(110.0f + 110.0f * pulse)});
            }
        }
    }

    inline void draw(const Gauges &g, Rectangle area)
    {
        if (!g.visible || area.width <= 0.0f || area.height <= 0.0f)
            return;
        const float unit = area.height / 480.0f; // 480 lines, like the original frame
        const float marginRight = 28.0f * unit;
        const float marginBottom = 20.0f * unit;
        const float right = area.x + area.width - marginRight;
        const float bottom = area.y + area.height - marginBottom;

        const float lifeFrac = g.lifeMax > 0.0f ? std::clamp(g.life / g.lifeMax, 0.0f, 1.0f) : 0.0f;
        const float gripFrac = g.gripMax > 0.0f ? std::clamp(g.grip / g.gripMax, 0.0f, 1.0f) : 0.0f;
        const float chargeFrac = std::clamp(g.charge / 100.0f, 0.0f, 1.0f);
        const bool lowLife = lifeFrac < 0.25f;
        const float pulse = lowLife ? 0.5f + 0.5f * std::sin(static_cast<float>(GetTime()) * 7.0f) : 0.0f;

        const Color frame{199, 165, 104, 245};     // warm gold, as the port's menu
        const Color track{24, 20, 18, 215};
        const Color health{205, 44, 50, 245};
        const Color healthLow{255, 86, 70, 250};
        const Color healthFill = lowLife ? mix(health, healthLow, 0.35f + 0.65f * pulse) : health;
        const Color highlight{255, 150, 132, 105};
        const Color grip{242, 201, 76, 250};

        // Health bar grows a little with the maximum life, right-aligned.
        const float widthScale = std::clamp(g.lifeMax / 100.0f, 1.0f, 1.55f);
        const float healthWidth = 120.0f * unit * widthScale;
        const float healthHeight = 9.0f * unit;
        const float healthX = right - healthWidth;
        const float healthY = bottom - healthHeight;
        healthBar(healthX, healthY, healthWidth, healthHeight, lifeFrac, frame, track, healthFill, highlight, pulse);
        // Lion medallion at the left end of the health bar.
        const float lionR = 9.0f * unit;
        lionIcon(healthX - lionR * 0.75f, healthY + healthHeight * 0.5f, lionR, frame);

        // Colossus life bar at the top centre. The original bar is part of the
        // skipped HUD script, so it is drawn here while a colossus is alive.
        if (g.bossVisible && g.bossLife > 0.0f)
        {
            const Color bossFill{214, 74, 58, 250};
            const Color bossHighlight{255, 168, 132, 105};
            const float bossWidth = 260.0f * unit;
            const float bossHeight = 8.0f * unit;
            const float bossX = area.x + (area.width - bossWidth) * 0.5f;
            const float bossY = area.y + 30.0f * unit;
            healthBar(bossX, bossY, bossWidth, bossHeight, g.bossLife, frame, track, bossFill, bossHighlight, 0.0f);
        }

        // Grip circle and tail above the health bar.
        const float radius = 10.5f * unit;
        const float circleX = right - radius;
        const float gap = 20.0f * unit;
        const float circleY = healthY - gap - radius;
        gripGauge(circleX, circleY, radius, g.gripMax, gripFrac, chargeFrac, frame, track, grip);
    }
#endif
}
