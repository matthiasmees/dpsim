# SPDX-License-Identifier: MPL-2.0

if(NOT DEFINED PREFIX OR NOT IS_DIRECTORY "${PREFIX}")
	message(FATAL_ERROR "Set PREFIX to the GUI install prefix")
endif()

if(APPLE)
	set(gui_bundle "${PREFIX}/dpsim-gui.app")
	set(gui_executable "${gui_bundle}/Contents/MacOS/dpsim-gui")
	set(gui_cpp_manifest
		"${gui_bundle}/Contents/Resources/dpsim-cxx-examples.json")
	set(gui_cpp_source_root
		"${gui_bundle}/Contents/Resources/dpsim/cxx")
	if(NOT IS_DIRECTORY "${gui_bundle}")
		message(FATAL_ERROR "The DPsim macOS application bundle was not installed")
	endif()
elseif(WIN32)
	set(gui_executable "${PREFIX}/bin/dpsim-gui.exe")
	set(gui_cpp_manifest "${PREFIX}/share/dpsim/dpsim-cxx-examples.json")
	set(gui_cpp_source_root "${PREFIX}/share/dpsim/cxx")
else()
	set(gui_executable "${PREFIX}/bin/dpsim-gui")
	set(gui_cpp_manifest "${PREFIX}/share/dpsim/dpsim-cxx-examples.json")
	set(gui_cpp_source_root "${PREFIX}/share/dpsim/cxx")
	set(gui_desktop_file "${PREFIX}/share/applications/dpsim-gui.desktop")
	set(gui_icon_file "${PREFIX}/share/icons/hicolor/1024x1024/apps/dpsim.png")
	if(NOT EXISTS "${gui_desktop_file}")
		message(FATAL_ERROR "The Linux desktop launcher was not installed")
	endif()
	if(NOT EXISTS "${gui_icon_file}")
		message(FATAL_ERROR "The Linux application icon was not installed")
	endif()
	file(READ "${gui_desktop_file}" gui_desktop_contents)
	if(NOT gui_desktop_contents MATCHES "Exec=dpsim-gui([\r\n]|$)" OR
			NOT gui_desktop_contents MATCHES "Icon=dpsim([\r\n]|$)")
		message(FATAL_ERROR "The Linux desktop launcher does not reference the installed executable and icon")
	endif()
endif()

foreach(required_path IN ITEMS
		"${gui_executable}"
		"${gui_cpp_manifest}"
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

if(DEFINED BUILD_ROOT AND EXISTS "${BUILD_ROOT}/CMakeCache.txt")
	file(READ "${BUILD_ROOT}/CMakeCache.txt" gui_build_cache)
	if(gui_build_cache MATCHES "DPSIM_BUILD_EXAMPLES:(BOOL|UNINITIALIZED)=ON" AND
			(NOT APPLE OR gui_build_cache MATCHES
			"DPSIM_GUI_BUNDLE_CXX_EXAMPLES:(BOOL|UNINITIALIZED)=ON"))
		file(READ "${gui_cpp_manifest}" gui_cpp_manifest_contents)
		string(REGEX MATCHALL
			"\"source\"[ \t]*:[ \t]*\"dpsim/examples/cxx/[^\"]+\""
			gui_cpp_source_entries "${gui_cpp_manifest_contents}")
		string(REGEX MATCHALL
			"\"installedExecutable\"[ \t]*:[ \t]*\"[^\"]+\""
			gui_cpp_executable_entries "${gui_cpp_manifest_contents}")
		list(LENGTH gui_cpp_source_entries gui_cpp_source_count)
		list(LENGTH gui_cpp_executable_entries gui_cpp_executable_count)
		if(gui_cpp_source_count EQUAL 0 OR
				NOT gui_cpp_source_count EQUAL gui_cpp_executable_count)
			message(FATAL_ERROR
				"The installed GUI C++ example manifest is empty or incomplete")
		endif()
		foreach(source_entry IN LISTS gui_cpp_source_entries)
			string(REGEX MATCH
				"dpsim/examples/cxx/([^\"]+)" source_match "${source_entry}")
			if(NOT source_match OR
					NOT EXISTS "${gui_cpp_source_root}/${CMAKE_MATCH_1}")
				message(FATAL_ERROR
					"The installed GUI is missing a C++ example source: ${source_entry}")
			endif()
		endforeach()
		foreach(executable_entry IN LISTS gui_cpp_executable_entries)
			string(REGEX MATCH
				"\"installedExecutable\"[ \t]*:[ \t]*\"([^\"]+)\""
				executable_match "${executable_entry}")
			if(NOT executable_match)
				message(FATAL_ERROR
					"Invalid installed C++ executable entry: ${executable_entry}")
			endif()
			if(APPLE)
				get_filename_component(executable_name "${CMAKE_MATCH_1}" NAME)
				set(installed_cpp_executable
					"${gui_bundle}/Contents/Helpers/cxx-examples/${executable_name}")
			else()
				set(installed_cpp_executable "${PREFIX}/${CMAKE_MATCH_1}")
			endif()
			if(NOT EXISTS "${installed_cpp_executable}")
				message(FATAL_ERROR
					"The installed GUI is missing a C++ example executable: ${installed_cpp_executable}")
			endif()
		endforeach()
		message(STATUS
			"Installed GUI C++ example sources and executables match the manifest")
	endif()
endif()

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

message(STATUS
	"DPsim GUI install component contains the app, example manifest, and required data")
