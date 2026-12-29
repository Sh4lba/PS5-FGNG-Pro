/* games/gta6/01.003.000/game.c - game profile: Grand Theft Auto VI, PPSA01547, version 01.003.000, by its data only.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Where the places come from: the owner's ViceTuner v2.4.3b-r3000 (its profile "01.003.000 data-only"), read live on a
 * PS5 Pro with firmware 14.23 by a read-only probe that never read the game's code. The two words are entries of the
 * tables of the game's two upscalers in its relocated data; the game's loader writes an address of the game there.
 *
 * What is missing for frame generation: the import stubs and slots, the memory budget's constants, the frame step's
 * writes, the code padding, the spare data and the scan-out buffers' size. The other profiles have them from a
 * readable copy of the game's code. They are left 0 here: none is guessed from another version, and the loader stops
 * before it would use one (loader/dataonly.h).
 */
#include "../../../common/ng_game.h"

const struct ng_game ng_game_gta6_ppsa01547_01_003_000 = {
    .name = "Grand Theft Auto VI",
    .title_id = "PPSA01547",
    .version = "01.003.000",
    .data_only = {
        .text_end = 0x08ec8000,
        .word = {
            { 0x0a2a45f8, 0x061f8f40 }, /* TAA2U: the table's Execute entry, and the function it names */
            { 0x0a2a4558, 0x061f4d40 }, /* PSSR: the same */
        },
    },
};
