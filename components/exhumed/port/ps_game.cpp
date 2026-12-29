// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-only
//
// What the platform layer asks the game (PCExhumed's own headers).

#include "build.h"
#include "compat.h"
#include "common_game.h"
#include "exhumed.h"
#include "osd.h"

#include "ps_tanmatsu.h"

// Set by the main loop, not in its menu (../patches.cmake).
bool psPlaying;

// Not in the king's speech (nFreeze), a demo, the cheat line (bHolly) or the
// console: those take the keys of a menu.
extern "C" bool ps_game_in_play(void)
{
    return psPlaying && !nFreeze && !bInDemo && !bHolly && !(osd != nullptr && (osd->flags & OSD_CAPTURE));
}

// As the menu's way out, from wherever the game reads its events: it writes
// the settings and ends in exit().
extern "C" void ps_game_quit(void)
{
    static bool done;
    if (done)
        return;
    done = true;
    ShutDown();
}
