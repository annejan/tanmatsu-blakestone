# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-2.0-or-later
idf_component_register(
	SRCS
		"main.c"
		"entry.c"
		"start.c"
	PRIV_REQUIRES
		esp_app_format
		esp_timer
		fatfs
		nvs_flash
		badge-bsp
		bstone
		tpk_audio
		tpk_sdlog
		tpk_crashlog
	INCLUDE_DIRS
		"."
)
if(BS_TEST)
	target_compile_definitions(${COMPONENT_LIB} PRIVATE BS_TEST=1 LOG_LOCAL_LEVEL=ESP_LOG_INFO)
endif()
if(BS_RELEASE)
	# Only warnings, and only in the start after a crash: main.c.
	target_compile_definitions(${COMPONENT_LIB} PRIVATE BS_RELEASE=1 LOG_LOCAL_LEVEL=ESP_LOG_WARN)
endif()
if(BS_TEST OR BS_RELEASE)
	# The report of a crash, with the log of all other components left out.
	idf_component_get_property(crashlog tpk_crashlog COMPONENT_LIB)
	target_compile_definitions(${crashlog} PRIVATE LOG_LOCAL_LEVEL=ESP_LOG_WARN)
endif()
# To see the report work: BS_START_TEST=1 make build ... hangs in the start, 2 crashes.
if(DEFINED ENV{BS_START_TEST})
	target_compile_definitions(${COMPONENT_LIB} PRIVATE BS_START_TEST=$ENV{BS_START_TEST})
endif()

# entry.c runs before ESP-IDF's own start-up code.
target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,-e,bs_call_start_cpu0" "-Wl,-u,bs_call_start_cpu0")
