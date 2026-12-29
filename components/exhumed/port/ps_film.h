// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-or-later
//
// BOOK.MOV read a part at a time, with the names of the MemoryReadStream that
// upstream's movie.cpp reads the whole file with (../patches.cmake).

#pragma once

#include "cache1d.h"
#include "compat.h"

#include <string.h>

class FilmStream
{
public:
    static constexpr int BUFFER = 32768;

    FilmStream(buildvfs_kfd file, uint8_t *buffer, int size) : file(file), buffer(buffer), left(size) {}

    uint8_t GetByte()
    {
        uint8_t v = 0;
        GetBytes(&v, 1);
        return v;
    }
    uint16_t GetUint16LE()
    {
        uint16_t const low = GetByte();
        return (uint16_t)(low | GetByte() << 8);
    }
    uint32_t GetUint32LE()
    {
        uint32_t const low = GetUint16LE();
        return low | (uint32_t)GetUint16LE() << 16;
    }
    int GetBytesLeft() const { return left; }
    // Fewer than asked for at the end of the file and after a read error.
    int GetBytes(void *to, int bytes)
    {
        int done = 0;
        while (done < bytes && left > 0)
        {
            if (at == have)
            {
                at   = 0;
                have = kread(file, buffer, min(left, BUFFER));
                if (have <= 0)
                {
                    have = left = 0;
                    break;
                }
            }
            int const n = min(bytes - done, have - at);
            if (to != nullptr)
                memcpy((uint8_t *)to + done, buffer + at, n);
            at += n;
            left -= n;
            done += n;
        }
        return done;
    }
    void SkipBytes(int bytes) { GetBytes(nullptr, bytes); }

private:
    buildvfs_kfd file;
    uint8_t     *buffer;
    int          left;          // of the file, from the next byte
    int          at = 0, have = 0;  // of the buffer
};
