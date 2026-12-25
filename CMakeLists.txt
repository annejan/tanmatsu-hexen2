# SPDX-FileCopyrightText: 2024 Nicolai Electronics
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: CC0-1.0
cmake_minimum_required(VERSION 3.10)
# The port kit's components, from the submodule at port-kit/.
set(EXTRA_COMPONENT_DIRS ${CMAKE_CURRENT_LIST_DIR}/port-kit/components)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
# The one OPL3 instrument bank the music uses (components/adlmidi,
# components/hexen2/port/h2_midi.c), and no XMI reader.
idf_build_set_property(ADLMIDI_BANKS "58")
idf_build_set_property(ADLMIDI_XMI OFF)
# make build RELEASE=1: leave out the debugging aids (see the Makefile)
if(H2_RELEASE)
    idf_build_set_property(COMPILE_DEFINITIONS "H2_RELEASE" APPEND)
endif()
project(application)
