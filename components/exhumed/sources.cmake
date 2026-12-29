# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-2.0-or-later
#
# nb_srcs: the files of NBlood that the badge and tools/host compile, in the
# folder ${NB}.

set(exhumed_names
    aistuff anims anubis bubbles bullet common config enginesubs exhumed exscript fish grenade grpscan gun init input
    items lavadude light lighting lion map menu mono move movie mummy network object osdcmds player queen ra ramses
    random rat record rex roach runlist save scorp sequence serial set snake sound spider status stream switch text2
    timer trigdat version view wasp)
set(build_names
    2d a-c baselayer cache1d clip colmatch common compat cpuid crc32 defs engine fix16 hash hightile klzw
    kplib md4 mhk mutex osd palette pngwrite pragmas screenshot screentext scriptfile sjson smalltextfont textfont tiles
    timer vfs)
set(build_c_names lz4 miniz miniz_tdef miniz_tinfl xxhash)
set(audio_names drivers flac formats fx_man mix mixst multivoc pitch vorbis xa xmp)
set(mact_names control joystick keyboard scriplib)

set(nb_srcs)
foreach(group "exhumed;exhumed/src" "build;build/src" "audio;audiolib/src" "mact;mact/src")
    list(GET group 0 list_name)
    list(GET group 1 dir)
    foreach(name ${${list_name}_names})
        list(APPEND nb_srcs ${NB}/${dir}/${name}.cpp)
    endforeach()
endforeach()
foreach(name ${build_c_names})
    list(APPEND nb_srcs ${NB}/build/src/${name}.c)
endforeach()
