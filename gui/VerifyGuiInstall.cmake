# SPDX-License-Identifier: MPL-2.0

if(NOT DEFINED PREFIX OR NOT IS_DIRECTORY "${PREFIX}")
	message(FATAL_ERROR "Set PREFIX to the GUI install prefix")
endif()

if(APPLE)
	set(gui_bundle "${PREFIX}/dpsim-gui.app")
	set(gui_executable "${gui_bundle}/Contents/MacOS/dpsim-gui")
	if(NOT IS_DIRECTORY "${gui_bundle}")
		message(FATAL_ERROR "The DPsim macOS application bundle was not installed")
	endif()
elseif(WIN32)
	set(gui_executable "${PREFIX}/bin/dpsim-gui.exe")
else()
	set(gui_executable "${PREFIX}/bin/dpsim-gui")
	if(NOT EXISTS "${PREFIX}/share/applications/dpsim-gui.desktop")
		message(FATAL_ERROR "The Linux desktop launcher was not installed")
	endif()
endif()

foreach(required_path IN ITEMS
		"${gui_executable}"
		"${PREFIX}/share/dpsim/gui-data/ieee39.json"
		"${PREFIX}/share/dpsim/gui-data/ieee118.json"
		"${PREFIX}/share/dpsim/gui-data/test-cim.xml"
		"${PREFIX}/share/dpsim/gui-data/symbols/line.svg"
		"${PREFIX}/share/dpsim/gui-data/symbols/transformer.svg")
	if(NOT EXISTS "${required_path}")
		message(FATAL_ERROR "Missing installed GUI file: ${required_path}")
	endif()
endforeach()

message(STATUS "DPsim GUI install component contains the app and required data")
