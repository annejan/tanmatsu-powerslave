# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-2.0-or-later
#
# The changes to NBlood's files, made in copies (copy_sources.cmake). Those to
# the engine are tanmatsu-blood's.

# The map limits of the original game: 1024 sectors, 8192 walls and 4096
# sprites, as in exhumed/src/engine.h. NBlood's own limits cost 8 MB more. And
# the largest screen that the panel can show.
nb_patch(build/include/build.h
"# define MAXSECTORS MAXSECTORSV8
# define MAXWALLS MAXWALLSV8
# define MAXSPRITES MAXSPRITESV8

# define MAXXDIM 10240
# define MAXYDIM 4320
# define MINXDIM 640
# define MINYDIM 480"
"# define MAXSECTORS MAXSECTORSV7
# define MAXWALLS MAXWALLSV7
# define MAXSPRITES MAXSPRITESV7

# define MAXXDIM 1024
# define MAXYDIM 640
# define MINXDIM 320
# define MINYDIM 200"
"#define MAXTILES 30720"
"#define MAXTILES 10240"
"#define MAXVOXELS 2048"
"#define MAXVOXELS 256"
)
# Room over room is for maps of a later format only: one level of it.
nb_patch(build/src/engine_priv.h
"# define YAX_MAXDRAWS 8"
"# define YAX_MAXDRAWS 1"
)
nb_patch(build/src/cache1d.cpp
"#define MAXCACHEOBJECTS 16384"
"#define MAXCACHEOBJECTS 4096"
)

# The engine asks for at least 640x400 and divides that by a scale of its
# own. The panel's PPA scales here.
nb_patch(build/src/engine.cpp
# Half a megabyte for each width of the view that is in use, for voxels.
# Upstream uses this smaller size on phones.
"# define DISTRECIPSIZ 131072"
"# define DISTRECIPSIZ (65536+256)"
"    daupscaledxdim = max(640, daupscaledxdim)@SEMI@
    daupscaledydim = max(400, daupscaledydim)@SEMI@"
"    daupscaledxdim = max(320, daupscaledxdim)@SEMI@
    daupscaledydim = max(200, daupscaledydim)@SEMI@
    daupscalefactor = 1@SEMI@
    videoCheckMode(&daupscaledxdim, &daupscaledydim, dabpp, davidoption, 0)@SEMI@"
# The monsters of PowerSlave look at sprite -1 when they have no target: at its
# place, height and sector. Give it a place of its own, with zeros.
"static spritetype sprite_s[MAXSPRITES]@SEMI@"
"static spritetype sprite_s[1 + MAXSPRITES]@SEMI@"
"    sprite = sprite_s@SEMI@"
"    sprite = sprite_s + 1@SEMI@"
# As for baselayer.cpp below.
"        *dynarray[i].ptr = Xrealloc(*dynarray[i].ptr, dynarray[i].size)@SEMI@"
"        *dynarray[i].ptr = ps_fast_realloc(*dynarray[i].ptr, dynarray[i].size)@SEMI@"
# A walk through all walls for each picture, for a flag of EDuke32 that the
# game's maps do not have. Look at 128 walls each time, and do the walk when
# one has the flag.
"    for (int i = 0@SEMI@ i < numwalls@SEMI@ ++i)
    {
        if ((wall[i].cstat & CSTAT_WALL_ROTATE_90) != CSTAT_WALL_ROTATE_90)"
"    static int psWalls, psNext@SEMI@
    static bool psRotated@SEMI@
    if (psWalls != numwalls)
    {
        psWalls = numwalls@SEMI@
        psNext = 0@SEMI@
        psRotated = false@SEMI@
    }
    for (int n = 128@SEMI@ n > 0 && psNext < numwalls@SEMI@ --n, ++psNext)
        psRotated |= (wall[psNext].cstat & CSTAT_WALL_ROTATE_90) != 0@SEMI@
    if (psNext >= numwalls)
        psNext = 0@SEMI@

    for (int i = 0@SEMI@ psRotated && i < numwalls@SEMI@ ++i)
    {
        if ((wall[i].cstat & CSTAT_WALL_ROTATE_90) != CSTAT_WALL_ROTATE_90)"
)

# The heap instead of smmalloc: port/ps_alloc.h.
nb_patch(build/include/compat.h
"#include \"smmalloc.h\""
"#include \"ps_alloc.h\""
)

# The clock: esp_timer instead of enet's.
nb_patch(build/src/timer.cpp
"#include \"enet.h\""
"extern \"C\" void ps_gettime(struct timespec*)@SEMI@"
"    enet_gettime(CLOCK_TYPE, &ts)@SEMI@"
"    ps_gettime(&ts)@SEMI@"
)

# Division without tables: port/ps_div.h.
nb_patch(build/include/pragmas.h
"#define DIVTABLESIZE 16384"
"#include \"ps_div.h\"
#define DIVTABLESIZE 1"
"    if ((d != lastd_s64) & !((uint64_t)d < DIVTABLESIZE))
        divtable64[0] = libdivide_s64_gen((lastd_s64 = d))@SEMI@

    return libdivide_s64_do(n, &divtable64[((uint64_t)d < DIVTABLESIZE) * d])@SEMI@"
"    return ps_div64(n, d)@SEMI@"
"    if ((d != lastd_s32) & !((uint32_t)d < DIVTABLESIZE))
        divtable32[0] = libdivide_s32_gen((lastd_s32 = d))@SEMI@

    return libdivide_s32_do(n, &divtable32[((uint32_t)d < DIVTABLESIZE) * d])@SEMI@"
"    return ps_div32(n, d)@SEMI@"
"    if ((d != lastd_s64_b) & !((uint64_t)d < DIVTABLESIZE))
        bfdivtable64[0] = libdivide_s64_branchfree_gen((lastd_s64_b = d))@SEMI@

    return libdivide_s64_branchfree_do(n, &bfdivtable64[((uint64_t)d < DIVTABLESIZE) * d])@SEMI@"
"    return ps_div64(n, d)@SEMI@"
"    if ((d != lastd_s32_b) & !((uint32_t)d < DIVTABLESIZE))
        bfdivtable32[0] = libdivide_s32_branchfree_gen((lastd_s32_b = d))@SEMI@

    return libdivide_s32_branchfree_do(n, &bfdivtable32[((uint32_t)d < DIVTABLESIZE) * d])@SEMI@"
"    return ps_div32(n, d)@SEMI@"
)

# The tables of one number for each column and row go to internal RAM.
nb_patch(build/src/baselayer.cpp
"        ylookup = (intptr_t *)Xaligned_alloc(16, lastyidx * sizeof(intptr_t))@SEMI@"
"        ylookup = (intptr_t *)ps_fast_realloc(NULL, lastyidx * sizeof(intptr_t))@SEMI@"
)

# The size of STUFF.DAT says which release it is. Upstream reads all of it (27
# MB) for a checksum, and looks for it in folders that the badge does not have.
nb_patch(exhumed/src/grpscan.cpp
"    LoadGameList()@SEMI@
    LoadGroupsCache()@SEMI@
"
"    LoadGameList()@SEMI@

    struct Bstat psStat@SEMI@
    if (Bstat(\"STUFF.DAT\", &psStat) == 0)
        for (grpinfo_t *info = listgrps@SEMI@ info@SEMI@ info = info->next)
            if (info->size == (int32_t)psStat.st_size)
            {
                foundgrps = (grpfile_t *)Xcalloc(1, sizeof(grpfile_t))@SEMI@
                foundgrps->filename = Xstrdup(\"STUFF.DAT\")@SEMI@
                foundgrps->type = info@SEMI@
                return 0@SEMI@
            }
    LOG_F(WARNING, \"The size of STUFF.DAT is not known\")@SEMI@
    return 0@SEMI@
"
)

nb_patch(exhumed/src/config.cpp
# The tile cache. The settings file cannot change it.
"int32_t MAXCACHE1DSIZE = (96*1024*1024)@SEMI@"
"int32_t MAXCACHE1DSIZE = (10*1024*1024)@SEMI@"
"    if (cachesize > MAXCACHE1DSIZE)
        MAXCACHE1DSIZE = cachesize@SEMI@"
""
"    MixRate = 44100@SEMI@"
"    MixRate = 22050@SEMI@"
# Keys that the badge has: the arrows walk as well, and F1 to F6 do what
# needs a key of a large keyboard. Upstream's table stays, without a use.
"const char keydefaults[kMaxGameFunctions * 2][kMaxGameFuncLen] =
{
"
"const char keydefaults[kMaxGameFunctions * 2][kMaxGameFuncLen] =
{
    \"W\", \"Up\",
    \"S\", \"Down\",
    \"Left\", \"Kpad4\",
    \"Right\", \"KPad6\",
    \"LAlt\", \"RAlt\",
    \"A\", \"\",
    \"D\", \"\",
    \"LShift\", \"RShift\",
    \"Space\", \"\",
    \"LCtrl\", \"\",
    \"RCtrl\", \"\",
    \"E\", \"\",
    \"PgUp\", \"\",
    \"PgDn\", \"\",
    \"Home\", \"\",
    \"Insert\", \"\",
    \"Delete\", \"\",
    \"T\", \"\",
    \"1\", \"\",
    \"2\", \"\",
    \"3\", \"\",
    \"4\", \"\",
    \"5\", \"\",
    \"6\", \"\",
    \"7\", \"\",
    \"Pause\", \"\",
    \"Tab\", \"\",
    \"=\", \"\",
    \"-\", \"\",
    \"F11\", \"F4\",
    \"Escape\", \"\",
    \"Kpad-\", \"\",
    \"Kpad+\", \"\",
    \"Enter\", \"F2\",
    \"[\", \"F1\",
    \"]\", \"F3\",
    \"`\", \"\",
    \"U\", \"\",
    \"I\", \"\",
    \"'\", \"\",
    \"@SEMI@\", \"\",
    \"CapLck\", \"F6\",
    \"F\", \"\",
    \"F7\", \"F5\",
}@SEMI@

const char upstreamkeydefaults[kMaxGameFunctions * 2][kMaxGameFuncLen] =
{
"
"    \"Fire\",
    \"Strafe\",
    \"Move_Forward\"
    \"\",
    \"\",
    \"\","
"    \"Fire\",
    \"Jump\",
    \"Open\",
    \"\",
    \"Previous_Weapon\",
    \"Next_Weapon\","
# A gamepad, which upstream has as a "TODO". Full deflection of the left stick
# is the speed of the keys.
"    // TODO:
    //CONFIG_SetGameControllerDefaultsStandard()@SEMI@"
"    static int const psButtons[15] = {
        gamefunc_Jump, gamefunc_Crouch, gamefunc_Open, gamefunc_Inventory, gamefunc_Map, -1, gamefunc_Escape, gamefunc_AutoRun,
        gamefunc_Look_Straight, gamefunc_Previous_Weapon, gamefunc_Next_Weapon, gamefunc_Third_Person_View,
        gamefunc_Map_Follow_Mode, gamefunc_Inventory_Left, gamefunc_Inventory_Right}@SEMI@
    for (int i=0@SEMI@ i<15@SEMI@ i++)
        CONFIG_SetJoystickButtonFunction(i, 0, psButtons[i])@SEMI@
    static int const psAxes[MAXJOYAXES] = {
        analog_strafing, analog_moving, analog_turning, analog_lookingupanddown, -1, -1, -1, -1, -1}@SEMI@
    for (int i=0@SEMI@ i<MAXJOYAXES@SEMI@ i++)
    {
        CONFIG_SetJoystickAnalogAxisFunction(i, psAxes[i])@SEMI@
        CONFIG_SetJoystickDigitalAxisFunction(i, 0, -1)@SEMI@
        CONFIG_SetJoystickDigitalAxisFunction(i, 1, i == 4 ? gamefunc_Run : i == 5 ? gamefunc_Fire : -1)@SEMI@
        CONFIG_SetJoystickAnalogAxisScale(i, i < 2 ? 122880 : DEFAULTJOYSTICKANALOGUESCALE)@SEMI@
        CONFIG_SetJoystickAnalogAxisInvert(i, 0)@SEMI@
        CONFIG_SetJoystickAnalogAxisDeadSaturate(i, DEFAULTJOYSTICKANALOGUEDEAD, DEFAULTJOYSTICKANALOGUESATURATE)@SEMI@
    }"
# The gamepad shows up after the start: numAxes is still 0 here.
"    for (int i=0@SEMI@ i<joystick.numAxes@SEMI@ i++)
        JOYSTICK_SetDeadZone("
"    for (int i=0@SEMI@ i<MAXJOYAXES@SEMI@ i++)
        JOYSTICK_SetDeadZone("
)

nb_patch(exhumed/src/exhumed.cpp
# port/ps_game.cpp: true in the main loop. Everything else that reads events is
# a menu, a film or a wait. (The renderer reads events too, by
# faketimerhandler(), and it draws both.)
"void faketimerhandler()
{"
"extern bool psPlaying@SEMI@

void faketimerhandler()
{"
"        if (levelnew >= 0)
        {
            CONTROL_BindsEnabled = 0@SEMI@
            goto LOOP1@SEMI@
        }
"
"        psPlaying = levelnew < 0@SEMI@
        if (levelnew >= 0)
        {
            CONTROL_BindsEnabled = 0@SEMI@
            goto LOOP1@SEMI@
        }
"
"                    CONTROL_BindsEnabled = 0@SEMI@
                    goto MENU@SEMI@"
"                    CONTROL_BindsEnabled = 0@SEMI@
                    psPlaying = false@SEMI@
                    goto MENU@SEMI@"
"                nMenu = menu_Menu(1)@SEMI@"
"                psPlaying = false@SEMI@
                nMenu = menu_Menu(1)@SEMI@"
# Escape in the king's speech goes on to the next level, without the menu.
"            if (BUTTON(gamefunc_Escape))"
"            if (BUTTON(gamefunc_Escape) && levelnew < 0)"
# Enter is a yes here too.
"if (levelnum == 0 || !Query(2, 4, \"Quit current game?\", \"Y/N\", 'Y', 13, 'N', 27))"
"if (levelnum == 0 || Query(2, 4, \"Quit current game?\", \"Y/N\", 'Y', 13, 'N', 27) < 2)"
# Escape ends the credits: they last five minutes.
"            if (KB_KeyDown[sc_F12])
            {
                nSecretSkipKeyCount++@SEMI@"
"            if (KB_KeyDown[sc_Escape])
            {
                fadecdaudio()@SEMI@
                ClearAllKeys()@SEMI@
                Clip()@SEMI@
                return@SEMI@
            }

            if (KB_KeyDown[sc_F12])
            {
                nSecretSkipKeyCount++@SEMI@"
"        if (KB_KeyWaiting()) {
            KB_GetCh()@SEMI@
        }"
"        if (KB_KeyWaiting() && KB_GetCh() == 27)
            fadecdaudio()@SEMI@"
)

# After death the game waits for "Open". Jump does as well: that is Space,
# the key of the original, and the first button of a gamepad.
nb_patch(exhumed/src/input.cpp
"    lLocalButtons |= BUTTON(gamefunc_Open) << 2@SEMI@"
"    lLocalButtons |= BUTTON(gamefunc_Open) << 2@SEMI@
    if (!PlayerList[nLocalPlayer].nHealth)
        lLocalButtons |= BUTTON(gamefunc_Jump) << 2@SEMI@"
)

# A new game needs a name. Without letters, as from a gamepad, it gets one.
nb_patch(exhumed/src/menu.cpp
"                if (nameList[nSlot][0] == 0) {
                    return -1@SEMI@
                }"
"                if (nameList[nSlot][0] == 0) {
                    Bsprintf(nameList[nSlot], \"GAME %d\", nSlot + 1)@SEMI@
                }"
# The story pictures have palettes of their own: the sides of a wide screen
# would keep the number of the game's black, which is cyan or yellow there.
"    overwritesprite(0, 0, cinematile, 0, 2, kPalNormal)@SEMI@
    videoNextPage()@SEMI@

    CinemaFadeIn()@SEMI@"
"    int psBlack = 0@SEMI@
    for (int i = 0, least = 1000@SEMI@ i < 256@SEMI@ i++)
    {
        int const sum = cinemapal[i * 3] + cinemapal[i * 3 + 1] + cinemapal[i * 3 + 2]@SEMI@
        if (sum < least)
        {
            least   = sum@SEMI@
            psBlack = i@SEMI@
        }
    }
    videoClearScreen(psBlack)@SEMI@
    overwritesprite(0, 0, cinematile, 0, 2, kPalNormal)@SEMI@
    videoNextPage()@SEMI@

    CinemaFadeIn()@SEMI@"
)

# The film: from the card, a part at a time, instead of 10 MB of memory. GOG's
# release has it inside an image of the CD: that is not looked for here.
nb_patch(exhumed/src/movie.cpp
"#include \"memorystream.h\""
"#include \"ps_film.h\""
"int ReadFrame(MemoryReadStream &ms)"
"int ReadFrame(FilmStream &ms)"
"        pMovieFile = new uint8_t[fileSize]@SEMI@
        if (pMovieFile)
            kread(hFile, pMovieFile, fileSize)@SEMI@

        kclose(hFile)@SEMI@"
"        pMovieFile = new uint8_t[FilmStream::BUFFER]@SEMI@"
"        // try read from the GOG versions game.gog image file
        fileSize = 9938599@SEMI@ // BOOK.MOV file size
        pMovieFile = new uint8_t[fileSize]@SEMI@
        if (!pMovieFile)
        {
            DebugOut(\"Can't open movie file %s\\n\", fileName)@SEMI@
            return@SEMI@
        }

        if (!LoadGOGBookMovie(pMovieFile, fileSize))
        {
            DebugOut(\"Can't open movie file %s\\n\", fileName)@SEMI@
            if (!pMovieFile)
                delete[] pMovieFile@SEMI@
            return@SEMI@
        }"
"        LOG_F(INFO, \"No film: %s\", fileName)@SEMI@
        return@SEMI@"
"    MemoryReadStream ms(pMovieFile, fileSize)@SEMI@"
"    FilmStream ms(hFile, pMovieFile, fileSize)@SEMI@"
"    if (pMovieFile)
        delete[] pMovieFile@SEMI@

#ifdef USE_OPENGL"
"    kclose(hFile)@SEMI@
    if (pMovieFile)
        delete[] pMovieFile@SEMI@

#ifdef USE_OPENGL"
)

# The driver is always stereo.
nb_patch(exhumed/src/sound.cpp
"    if (FX_Init(NumVoices, NumChannels, MixRate, initdata) != FX_Ok)"
"    if (FX_Init(NumVoices, 2, MixRate, initdata) != FX_Ok)"
# A sprite that is not in the map has sector 1024: one past the end of the
# table. AddressSanitizer found it at the start of the last level.
"void GetSpriteSoundPitch(short nSector, int *pVolume, int *pPitch)
{
    if (nSector < 0)"
"void GetSpriteSoundPitch(short nSector, int *pVolume, int *pPitch)
{
    if (nSector < 0 || nSector >= kMaxSectors)"
# No channel is left when all of them play something more important.
"    if (FX_SoundValidAndActive(vdi->hFX))"
"    if (vdi != NULL && FX_SoundValidAndActive(vdi->hFX))"
)
