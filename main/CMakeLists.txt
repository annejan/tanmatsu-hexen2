# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: CC0-1.0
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
		tpk_audio
		tpk_badge_hid
		tpk_crashlog
		tpk_sdlog
		hexen2
	INCLUDE_DIRS
		"."
)
