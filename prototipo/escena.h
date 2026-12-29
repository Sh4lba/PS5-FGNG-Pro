/* escena.h - where the test scene's camera and cars are at a time, as the block of shaders/prototipo/escena.comp.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Plain C, no state: the Mac's measurement and the console's prototype give the shader the same places. The vectors of
 * a frame lead from `now` back to `before`, the time of the game frame before it. For a frame drawn only to be compared
 * (the scene at the time of an added frame) `before` does not matter.
 */
#ifndef PROTOTIPO_ESCENA_H
#define PROTOTIPO_ESCENA_H

#include <math.h>
#include <stdint.h>
#include <string.h>

/* std140: the members in the shader's order, no gaps */
struct escena_bloque {
    int32_t shown[2], render[2];
    float cam_now[4], cam_before[4], turn[4], ahead[4], traffic[4];
    uint32_t pitch, from_fps, to_fps, flags;
};

#define ESCENA_SPEED 17.0  /* metres a second: 61 km/h */
#define ESCENA_FOCAL 0.95f /* of the picture's height */
#define ESCENA_EYE   1.7f

static inline void escena_lugar(double t, float cam[4], float turn[2], float ahead[2], float *traffic)
{
    const double z = ESCENA_SPEED * t, yaw = 0.16 * sin(0.9 * t);
    cam[0] = (float)(1.7 + 0.5 * sin(0.7 * t)), cam[1] = ESCENA_EYE, cam[2] = (float)z, cam[3] = 0.0f;
    turn[0] = (float)sin(yaw), turn[1] = (float)cos(yaw);
    ahead[0] = (float)(1.9 + 0.7 * sin(1.3 * t + 0.6)), ahead[1] = (float)(z + 9.0 + 0.8 * sin(0.8 * t));
    *traffic = (float)(-13.0 * t);
}

static inline struct escena_bloque escena_en(double now, double before, int w, int h, int rw, int rh, uint32_t pitch,
                                             uint32_t from_fps, uint32_t to_fps)
{
    struct escena_bloque b;
    memset(&b, 0, sizeof b);
    b.shown[0] = w, b.shown[1] = h, b.render[0] = rw, b.render[1] = rh;
    escena_lugar(now, b.cam_now, &b.turn[0], &b.ahead[0], &b.traffic[0]);
    escena_lugar(before, b.cam_before, &b.turn[2], &b.ahead[2], &b.traffic[1]);
    b.traffic[2] = ESCENA_FOCAL;
    b.pitch = pitch, b.from_fps = from_fps, b.to_fps = to_fps;
    return b;
}

#endif
