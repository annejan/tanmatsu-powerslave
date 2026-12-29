// SPDX-FileCopyrightText: 2010-2019 EDuke32 developers and contributors
// SPDX-FileCopyrightText: 2019 sirlemonhead, Nuke.YKT
// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-only
//
// The CD tracks, in place of exhumed/src/cd.cpp, which reads a whole track (up
// to 10 MB) into memory. Here ps_music.c streams it from the card.

#include "compat.h"
#include "cd.h"
#include "config.h"
#include "exhumed.h"
#include "log.h"

#include "ps_tanmatsu.h"

static int fade_volume;

void setCDaudiovolume(int val) { ps_music_volume(val); }

bool playCDtrack(int nTrack, bool bLoop)
{
    // Steam's release has the first name, the second is Exhumed's. FAT does
    // not tell upper case from lower case.
    static char const* const names[] = {"Track%02d.ogg", "exhumed%02d.ogg"};

    if (nTrack < 2)
        return false;

    StopCD();
    if (bNoSound)
        return false;
    for (auto format : names)
    {
        char name[24];
        Bsnprintf(name, sizeof(name), format, nTrack);
        if (ps_music_play(name, bLoop))
        {
            ps_music_volume(MusicVolume);
            return true;
        }
    }
    LOG_F(INFO, "No music track %02d", nTrack);
    return false;
}

bool CDplaying() { return ps_music_playing(); }

void StopCD() { ps_music_stop(); }

void StartfadeCDaudio()
{
    if (CDplaying())
        fade_volume = MusicVolume;
}

int StepFadeCDaudio()
{
    if (!CDplaying())
        return 0;

    fade_volume -= 8;
    if (fade_volume > 0)
    {
        setCDaudiovolume(fade_volume);
        return 1;
    }
    // Upstream leaves a track on that plays at volume 0, and the next level
    // then keeps it.
    fade_volume = 0;
    StopCD();
    return 0;
}

int fadecdaudio()
{
    StartfadeCDaudio();
    while (StepFadeCDaudio())
        WaitTicks(1);
    return 1;
}
