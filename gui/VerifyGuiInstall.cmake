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
		"${PREFIX}/share/dpsim/gui-data/test-cim-dynamics.xml"
		"${PREFIX}/share/dpsim/gui-data/symbols/line.svg"
		"${PREFIX}/share/dpsim/gui-data/symbols/transformer.svg"
		"${PREFIX}/share/licenses/dpsim/LICENSE"
		"${PREFIX}/share/licenses/dpsim/THIRD_PARTY_NOTICES.md")
	if(NOT EXISTS "${required_path}")
		message(FATAL_ERROR "Missing installed GUI file: ${required_path}")
	endif()
endforeach()

if(UNIX AND NOT APPLE)
	find_program(LDD_EXECUTABLE ldd REQUIRED)
	execute_process(
		COMMAND "${LDD_EXECUTABLE}" "${gui_executable}"
		RESULT_VARIABLE ldd_result
		OUTPUT_VARIABLE ldd_output
		ERROR_VARIABLE ldd_error)
	if(NOT ldd_result EQUAL 0)
		message(FATAL_ERROR "Could not inspect installed GUI libraries: ${ldd_error}")
	endif()
	if(ldd_output MATCHES "not found")
		message(FATAL_ERROR "The installed GUI has unresolved runtime libraries:\n${ldd_output}")
	endif()
	if(DEFINED BUILD_ROOT AND NOT BUILD_ROOT STREQUAL "")
		file(REAL_PATH "${BUILD_ROOT}" build_root_real)
		string(FIND "${ldd_output}" "${build_root_real}" build_root_match)
		if(NOT build_root_match EQUAL -1)
			message(FATAL_ERROR
				"The installed GUI still loads a library from the build tree ${build_root_real}:\n${ldd_output}")
		endif()
	endif()
	message(STATUS "Installed GUI runtime libraries resolve without build-tree dependencies")
endif()

message(STATUS "DPsim GUI install component contains the app and required data")
