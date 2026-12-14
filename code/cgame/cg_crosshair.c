/*
===========================================================================
FnQL-game -- clean-room Quake Live compatible game modules.

This file is part of FnQL-game and is free software; you can redistribute
it and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 2 of the License,
or (at your option) any later version.
===========================================================================
*/

/* Quake Live crosshair, retail 0x1000c2a0 with hit styles 0x1000c0a0.
 * Observed:
 *
 * - cg_drawCrosshair picks crosshair n % 30; zero (or a multiple of 30)
 *   and third-person views draw nothing.
 * - Colour: with cg_crosshairHealth the health/armor tint, otherwise the
 *   26-entry cg_crosshairColor table; either scaled by
 *   cg_crosshairBrightness, alpha 1.
 * - Size cg_crosshairSize (default 32). When the last item pickup is newer
 *   than the last hit, cg_crosshairPulse grows it by up to t / 200 for
 *   200 ms; otherwise the hit style applies.
 * - A hit is recorded when PERS_HITS rises outside intermission for a
 *   non-spectator (0x10043c2c): the time, and level generic1 / 64 + 1.
 *   cg_crosshairHitStyle 1-8 combine a colour (by level: 1 light blue,
 *   2 yellow, 3 orange, 4 red; or the cg_crosshairHitColor entry) and a
 *   growth of f * (level, or 1 for the fixed styles), f = elapsed /
 *   cg_crosshairHitTime, while elapsed is in (0, hit time). The hit colour
 *   replaces the crosshair colour unscaled.
 * - Placement uses vidWidth / 640 for size and offsets on both axes,
 *   centred in the refdef, with cg_crosshairX/Y. */

#include "cg_local.h"
#include <math.h>

enum {
    CG_XHAIR_REACT_NONE = 0,
    CG_XHAIR_REACT_HIT = 1,
    CG_XHAIR_REACT_PICKUP = 2,
    CG_XHAIR_REACT_BOTH = 3
};

typedef struct {
    const vmCvar_t *index;
    const vmCvar_t *size;
    const vmCvar_t *color;
    const vmCvar_t *brightness;
    const vmCvar_t *alpha;
    const vmCvar_t *health;
    const vmCvar_t *offsetX;
    const vmCvar_t *offsetY;
    const vmCvar_t *outline;
    const vmCvar_t *outlineThickness;
    const vmCvar_t *react;
} cgCrosshairLayer_t;

static const cgCrosshairLayer_t crosshairLayers[3] = {
    { &cg_drawCrosshair, &cg_crosshairSize, &cg_crosshairColor, &cg_crosshairBrightness,
      &cg_crosshairAlpha, &cg_crosshairHealth, &cg_crosshairX, &cg_crosshairY,
      &cg_crosshairOutline, &cg_crosshairOutlineThickness, &cg_crosshairReact },
    { &cg_drawCrosshair2, &cg_crosshair2Size, &cg_crosshair2Color, &cg_crosshair2Brightness,
      &cg_crosshair2Alpha, &cg_crosshair2Health, &cg_crosshair2X, &cg_crosshair2Y,
      &cg_crosshair2Outline, &cg_crosshair2OutlineThickness, &cg_crosshair2React },
    { &cg_drawCrosshair3, &cg_crosshair3Size, &cg_crosshair3Color, &cg_crosshair3Brightness,
      &cg_crosshair3Alpha, &cg_crosshair3Health, &cg_crosshair3X, &cg_crosshair3Y,
      &cg_crosshair3Outline, &cg_crosshair3OutlineThickness, &cg_crosshair3React },
};

static const float crosshairColors[26][3] = {
    { 1, 0, 0 }, { 1, 0.2734375f, 0 }, { 1, 0.5f, 0 }, { 1, 0.734375f, 0 }, { 1, 1, 0 },
    { 0.734375f, 1, 0 }, { 0.5f, 1, 0 }, { 0.2734375f, 1, 0 }, { 0, 1, 0 }, { 0, 1, 0.2734375f },
    { 0, 1, 0.5f }, { 0, 1, 0.734375f }, { 0, 1, 1 }, { 0, 0.734375f, 1 }, { 0, 0.5f, 1 },
    { 0, 0.2734375f, 1 }, { 0, 0, 1 }, { 0.2734375f, 0, 1 }, { 0.5f, 0, 1 }, { 0.734375f, 0, 1 },
    { 1, 0, 1 }, { 1, 0, 0.734375f }, { 1, 0, 0.5f }, { 1, 0, 0.2734375f }, { 1, 1, 1 },
    { 0.5f, 0.5f, 0.5f } };

void CG_CrosshairColorEntry(int index, vec4_t color) {
    int entry = index - 1;
    if (entry < 0 || entry > 25) entry = 0;
    VectorCopy(crosshairColors[entry], color);
    color[3] = 1;
}

void CG_RecordCrosshairHit(const playerState_t *ps, const playerState_t *ops) {
    if (ps->persistant[PERS_HITS] > ops->persistant[PERS_HITS]) {
        cg.crosshairHitLevel = (ps->generic1 >> 6) + 1;
        cg.crosshairHitTime = cg.time;
    }
}

/* Retail 0x1000c0a0. Returns qtrue when it set the colour. */
qboolean CG_CrosshairHitStyle(float *w, float *h, vec4_t color) {
    static const struct { qboolean tint, grow, fixed, custom; } styles[8] = {
        { qtrue, qfalse, qfalse, qfalse }, { qtrue, qfalse, qfalse, qtrue },
        { qfalse, qtrue, qfalse, qfalse }, { qtrue, qtrue, qfalse, qfalse },
        { qtrue, qtrue, qfalse, qtrue }, { qfalse, qtrue, qtrue, qfalse },
        { qtrue, qtrue, qtrue, qfalse }, { qtrue, qtrue, qtrue, qtrue } };
    const int style = cg_crosshairHitStyle.integer - 1;
    float elapsed, fraction;
    if (style < 0 || style > 7) return qfalse;
    elapsed = (float)(cg.time - cg.crosshairHitTime);
    if (!(elapsed > 0) || !(cg_crosshairHitTime.value > elapsed)) return qfalse;
    fraction = elapsed / cg_crosshairHitTime.value;
    if (styles[style].grow) {
        const float amount = styles[style].fixed ? 1.0f : (float)cg.crosshairHitLevel;
        const float factor = (float)(amount * fraction + 1.0);
        *h *= factor;
        *w *= factor;
    }
    if (!styles[style].tint) return qfalse;
    if (styles[style].custom) {
        CG_CrosshairColorEntry(cg_crosshairHitColor.integer, color);
        return qtrue;
    }
    color[0] = 0.25f; color[1] = 0.5f; color[2] = 1; color[3] = 1;
    switch (cg.crosshairHitLevel) {
    case 2: color[0] = 1; color[1] = 1; color[2] = 0; break;
    case 3: color[0] = 1; color[1] = 0.5f; color[2] = 0; break;
    case 4: color[0] = 1; color[1] = 0; color[2] = 0; break;
    default: break;
    }
    return qtrue;
}

static void CG_CrosshairApplyPickupPulse(float *w, float *h) {
    float elapsed;
    if (!cg_crosshairPulse.integer) return;
    elapsed = (float)(cg.time - cg.itemPickupBlendTime);
    if (elapsed > 0 && 200.0 > elapsed) {
        const float factor = (float)(elapsed / 200.0 + 1.0);
        *w *= factor;
        *h *= factor;
    }
}

static void CG_DrawOutlinedCrosshairShader(float x, float y, float w, float h,
                                           qhandle_t shader, const vec4_t color,
                                           float outlineRadiusPx) {
    static const float twoPi = 6.283185307f;
    if (outlineRadiusPx >= 0.5f) {
        float outlineAlpha = color[3];
        vec4_t outlineColor;
        int seenX[128], seenY[128];
        int numSeen = 0;
        int rings, ring;
        if (outlineRadiusPx < 1.0f) {
            outlineRadiusPx = 1.0f;
        } else if (outlineRadiusPx > 32.0f) {
            outlineRadiusPx = 32.0f;
        }
        if (outlineAlpha < 0.99f) {
            /* Compensate for overlapping directional stamps so semi-transparent outlines stay translucent. */
            outlineAlpha = 1.0f - powf(1.0f - outlineAlpha, 1.0f / 3.0f);
        }
        outlineColor[0] = 0.0f; outlineColor[1] = 0.0f; outlineColor[2] = 0.0f; outlineColor[3] = outlineAlpha;
        rings = (int)ceilf(outlineRadiusPx / 0.85f);
        if (rings < 1) rings = 1;
        if (rings > 8) rings = 8;
        trap_R_SetColor(outlineColor);
        for (ring = 1; ring <= rings; ++ring) {
            const float radius = outlineRadiusPx * ((float)ring / (float)rings);
            const int dirs = (radius <= 1.5f) ? 8 : (radius <= 4.0f) ? 12 : 16;
            const float stepAngle = twoPi / (float)dirs;
            int d;
            for (d = 0; d < dirs; ++d) {
                const float angle = stepAngle * (float)d;
                const int dx = (int)floorf(cosf(angle) * radius + 0.5f);
                const int dy = (int)floorf(sinf(angle) * radius + 0.5f);
                int k;
                qboolean dup = (dx == 0 && dy == 0);
                for (k = 0; !dup && k < numSeen; ++k) {
                    if (seenX[k] == dx && seenY[k] == dy) {
                        dup = qtrue;
                    }
                }
                if (dup) {
                    continue;
                }
                if (numSeen < (int)(sizeof(seenX) / sizeof(seenX[0]))) {
                    seenX[numSeen] = dx;
                    seenY[numSeen] = dy;
                    ++numSeen;
                }
                trap_R_DrawStretchPic(x + (float)dx, y + (float)dy,
                                      w, h, 0, 0, 1, 1, shader);
            }
        }
    }
    trap_R_SetColor(color);
    trap_R_DrawStretchPic(x, y, w, h, 0, 0, 1, 1, shader);
    trap_R_SetColor(NULL);
}

static void CG_DrawCrosshairLayer(const cgCrosshairLayer_t *layer, float scale) {
    const int index = layer->index->integer;
    vec4_t color;
    float w, h, x, y, drawX, drawY, brightness, alpha;
    float outlinePx = 0.0f;
    int react;
    qhandle_t shader;

    if (index <= 0 || index % 30 == 0) return;
    w = h = layer->size->value;
    if (w <= 0.0f) return;
    alpha = layer->alpha->value;
    if (alpha < 0.0f) alpha = 0.0f;
    if (alpha > 1.0f) alpha = 1.0f;
    if (alpha <= 0.0f) return;

    if (layer->health->integer) {
        CG_GetColorForHealth(cg.snap->ps.stats[STAT_HEALTH], cg.snap->ps.stats[STAT_ARMOR], color);
    } else {
        CG_CrosshairColorEntry(layer->color->integer, color);
    }
    brightness = layer->brightness->value;
    color[0] *= brightness;
    color[1] *= brightness;
    color[2] *= brightness;
    color[3] = alpha;

    react = layer->react->integer & CG_XHAIR_REACT_BOTH;
    if (react == CG_XHAIR_REACT_BOTH) {
        if (cg.itemPickupBlendTime > cg.crosshairHitTime) {
            CG_CrosshairApplyPickupPulse(&w, &h);
        } else {
            CG_CrosshairHitStyle(&w, &h, color);
        }
    } else if (react & CG_XHAIR_REACT_PICKUP) {
        CG_CrosshairApplyPickupPulse(&w, &h);
    } else if (react & CG_XHAIR_REACT_HIT) {
        CG_CrosshairHitStyle(&w, &h, color);
    }
    color[3] = alpha;

    x = (float)layer->offsetX->integer * scale;
    y = (float)layer->offsetY->integer * scale;
    w *= scale;
    h *= scale;
    drawX = floorf((float)(cg.refdef.x + x + (cg.refdef.width - h) * 0.5) + 0.5f);
    drawY = floorf((float)(cg.refdef.y + y + (cg.refdef.height - w) * 0.5) + 0.5f);
    if (layer->outline->integer) {
        float thickness = layer->outlineThickness->value;
        if (thickness < 0.0f) {
            thickness = cg_crosshairOutlineThickness.value;
        }
        if (thickness > 0.0f) {
            outlinePx = thickness * scale;
        }
    }
    shader = cgs.media.crosshairShader[(index % 30 - 1 + CG_NUM_CROSSHAIRS) % CG_NUM_CROSSHAIRS];
    CG_DrawOutlinedCrosshairShader(drawX, drawY, h, w, shader, color, outlinePx);
}

void CG_DrawQLCrosshair(void) {
    float scale;
    int i;
    if (cg.renderingThirdPerson || !cg.snap) return;
    scale = (float)(cgs.glconfig.vidWidth / 640.0);
    for (i = 0; i < (int)(sizeof(crosshairLayers) / sizeof(crosshairLayers[0])); ++i) {
        CG_DrawCrosshairLayer(&crosshairLayers[i], scale);
    }
}
