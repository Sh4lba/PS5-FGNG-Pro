/* consola_falsa.hpp - a stand-in console for the prototype's own code (prototipo/ps5): time, screen, memory and GPU.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * It takes the place of prototipo/ps5/consola.c. The command words the prototype submits are read one by one, their
 * tables taken apart, and either only followed (which frame is in which picture) or run (the shaders as C++). The clock
 * is a made-up one, so a run of 40 seconds takes a moment and is the same each time.
 * What it cannot tell: whether the real GPU, firmware 14.23 or the system's libraries behave like this.
 */
#ifndef PROTOTIPO_MAC_CONSOLA_FALSA_HPP
#define PROTOTIPO_MAC_CONSOLA_FALSA_HPP

#include <csetjmp>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "../plan.h"

namespace falsa {

struct Settings {
    double scene_ms = 3.0, make_ms = 5.0;    /* the GPU's time at 4K for the scene's passes and for FGNG's */
    double small_share = 0.28;               /* of it, at 1080p */
    uint64_t memory = 1ull << 30;            /* what can be taken in one piece */
    const char *game = nullptr;              /* a game that is open */
    int lost_at = 0;                         /* the submission the GPU never finishes */
    int slow_at = 0;                         /* the submission that takes slow_ms longer */
    double slow_ms = 0.0;
    bool own_times = true;                   /* the display tells the time of its flips */
    int flips_refused_at = 0;                /* from this flip on the display takes no more */
    bool repeats_refused = false;            /* a flip to the picture already shown is refused */
    bool blind = false;                      /* the display never tells which picture it shows */
    bool run_shaders = false;
    double refresh_ms = 1000.0 / 59.94;
    double longest_ms = 0.0;                 /* VRR: with no picture to show, a refresh lasts this long. 0 = no VRR */
    double nap_late_ms = 0.0;                /* a sleep lasts up to this much longer than asked */
    std::string folder;                      /* for the files the prototype writes; empty = the console's, which is not here */
    /* the moment (1/60 s at a speed of 1) a picture with this name must hold; none = the name is that moment */
    std::function<double(uint64_t)> moment;
#ifdef PROTOTIPO_VRR
    /* the GPU's time at 4K for FGNG's three groups, as it is and with the optimised passes; the field by its size */
    double vectors_ms = 0.4, snap_ms = 0.12, field_ms = 1.06, resolve_ms = 1.97, short_resolve_ms = 1.4;
    double turns_per_ms = 1402.0;            /* of the work for nothing (measured on the console, carga/) */
    int stuck_at = 0;                        /* from this flip on the screen shows no other picture */
#endif
};

struct State {
    std::vector<std::string> log, faults;
    int submissions = 0, notes = 0, flips = 0;
    int stayed = 0;             /* consola_stay was called: the program waits to be closed */
    bool shown_at_stay = false; /* and a picture was still on the screen */
    bool taken = false; /* memory was taken at some time */
    bool ended = false; /* consola_gpu_lost was called */
};

/* a run of `body` on a new console; what it told and what it did wrong */
State run(const Settings &settings, const std::function<void()> &body);

/* the shader files, once: their tables' window is set to where this Mac's memory lies. false = a file is missing */
bool load_shaders(const std::string &folder);

} // namespace falsa

#endif
