# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-2.0-or-later
idf_component_register(
	SRCS
		"main.c"
	PRIV_REQUIRES
		esp_app_format
		esp_lcd
		fatfs
		nvs_flash
		badge-bsp
		pax-gfx
		exhumed
		tpk_audio
		tpk_sdlog
		tpk_crashlog
	INCLUDE_DIRS
		"."
)
if(PS_RELEASE)
	target_compile_definitions(${COMPONENT_LIB} PRIVATE PS_RELEASE=1)
endif()
