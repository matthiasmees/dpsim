find_package(Qt6 6.5 REQUIRED COMPONENTS Quick QuickControls2 Concurrent Qml Network Svg)
find_package(ZLIB REQUIRED)
if(DPSIM_GUI_ENABLE_QML_TESTS)
	find_package(Qt6 6.5 REQUIRED COMPONENTS Test)
endif()

qt_standard_project_setup()
qt_policy(SET QTP0001 NEW)

# The repository applies -Ofast to optimized GNU builds. That enables
# -ffinite-math-only, which lets the compiler assume NaN and infinity never
# occur and optimize away std::isfinite checks. The GUI validates user-entered
# values and exports simulation results, so retain IEEE finite checks here.
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
	add_compile_options(-fno-finite-math-only)
endif()

# GUI implementation is organized by feature under src/ and matching
# interfaces under include/dpsim-gui/. Keep this as the only source discovery
# boundary: adding a source/header in those directories automatically joins
# the application target on the next CMake configure.
file(GLOB_RECURSE DPSIM_GUI_SOURCES CONFIGURE_DEPENDS
	"${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")
file(GLOB_RECURSE DPSIM_GUI_HEADERS CONFIGURE_DEPENDS
	"${CMAKE_CURRENT_SOURCE_DIR}/include/dpsim-gui/*.h")

# Unit-test translation units define their own Qt test entry point. They are
# built by GuiTests.cmake, never linked into the desktop application.
foreach(source IN LISTS DPSIM_GUI_SOURCES)
	get_filename_component(source_name "${source}" NAME_WE)
	if(source_name MATCHES "Tests$")
		list(REMOVE_ITEM DPSIM_GUI_SOURCES "${source}")
	endif()
endforeach()

# Keep optional UI verification helpers behind the existing Qt Test option.
set(DPSIM_GUI_OPTIONAL_TEST_STEMS
	BenchmarkSwitchingVerifier ComponentDropVerifier
	ComponentPortConnectionVerifier CppImportPathVerifier
	CppImportExportVerifier LayoutZoomStressVerifier
	LargeNetworkInteractionsVerifier UndoRedoVerifier
	ThemeConsistencyVerifier PlotRenderCacheVerifier
	CsvResultSamplingVerifier PlotWorkspaceVerifier SequentialRunsVerifier)
if(NOT DPSIM_GUI_ENABLE_QML_TESTS)
	foreach(optional_stem IN LISTS DPSIM_GUI_OPTIONAL_TEST_STEMS)
		foreach(source_list IN ITEMS DPSIM_GUI_SOURCES DPSIM_GUI_HEADERS)
			foreach(source IN LISTS ${source_list})
				get_filename_component(source_name "${source}" NAME_WE)
				if(source_name STREQUAL optional_stem)
					list(REMOVE_ITEM ${source_list} "${source}")
				endif()
			endforeach()
		endforeach()
	endforeach()
endif()

qt_add_executable(dpsim-gui ${DPSIM_GUI_SOURCES} ${DPSIM_GUI_HEADERS})
# Preserve the original flat Qt resource names while the files live in topic
# folders. This keeps local QML imports and the visual application unchanged.
file(GLOB_RECURSE DPSIM_GUI_QML_FILES CONFIGURE_DEPENDS
	"${CMAKE_CURRENT_SOURCE_DIR}/qml/*.qml"
	"${CMAKE_CURRENT_SOURCE_DIR}/qml/*.js")
foreach(qml_file IN LISTS DPSIM_GUI_QML_FILES)
	get_filename_component(qml_alias "${qml_file}" NAME)
	set_source_files_properties("${qml_file}" PROPERTIES
		QT_RESOURCE_ALIAS "${qml_alias}")
endforeach()

qt_add_qml_module(dpsim-gui
	URI DPsim.Gui
	VERSION 1.0
	QML_FILES ${DPSIM_GUI_QML_FILES}
	RESOURCES
		assets/README.md
		assets/dpsim_icon_dark.png
		assets/dpsim_icon_light.png
		assets/symbols.json
		assets/ac_source_horizontal.svg
		assets/ac_source_vertical.svg
		assets/dc_voltage_source_horizontal.svg
		assets/dc_voltage_source_vertical.svg
		assets/dc_current_source_horizontal.svg
		assets/dc_current_source_vertical.svg
		assets/busbar_horizontal.svg
		assets/busbar_vertical.svg
		assets/capacitor_horizontal.svg
		assets/capacitor_vertical.svg
		assets/converter_horizontal.svg
		assets/converter_vertical.svg
		assets/generator_horizontal.svg
		assets/generator_vertical.svg
		assets/inductor_horizontal.svg
		assets/inductor_vertical.svg
		assets/load_horizontal.svg
		assets/load_vertical.svg
		assets/resistor_horizontal.svg
		assets/resistor_vertical.svg
		assets/transformer_horizontal.svg
		assets/transformer_vertical.svg
		assets/pi_line_horizontal.svg
		assets/pi_line_vertical.svg
		data/symbols/bus.svg
		data/symbols/source.svg
		data/symbols/generator.svg
		data/symbols/load.svg
		data/symbols/line.svg
		data/symbols/transformer.svg
		data/symbols/motor.svg
		data/symbols/resistor.svg
		data/symbols/inductor.svg
		data/symbols/capacitor.svg
		data/symbols/switch.svg
		data/symbols/converter.svg
		data/symbols/README.md
)

# One declarative catalog is the source of GUI component names, palette
# placement, terminal counts, and per-domain DPsim model registrations. Extend
# gui/catalog/components.json to expose another supported model in the UI.
set(DPSIM_GUI_COMPONENT_CATALOG
	"${CMAKE_CURRENT_SOURCE_DIR}/catalog/components.json")
set_source_files_properties("${DPSIM_GUI_COMPONENT_CATALOG}" PROPERTIES
	QT_RESOURCE_ALIAS "component-catalog.json")
qt_add_resources(dpsim-gui dpsim_gui_component_catalog
	PREFIX "/dpsim/gui"
	FILES "${DPSIM_GUI_COMPONENT_CATALOG}")

set(DPSIM_GUI_INCLUDE_DIRS)
foreach(header IN LISTS DPSIM_GUI_HEADERS)
	get_filename_component(header_dir "${header}" DIRECTORY)
	list(APPEND DPSIM_GUI_INCLUDE_DIRS "${header_dir}")
endforeach()
list(REMOVE_DUPLICATES DPSIM_GUI_INCLUDE_DIRS)
target_include_directories(dpsim-gui PRIVATE
	${DPSIM_GUI_INCLUDE_DIRS}
	${PROJECT_SOURCE_DIR}/dpsim/examples/cxx)
foreach(dpsim_gui_build_field IN ITEMS
	DPSIM_VERSION DPSIM_GIT_REV DPSIM_GIT_BRANCH DPSIM_VARIANT DPSIM_BUILD_DATE)
	if("${${dpsim_gui_build_field}}" STREQUAL "")
		set(${dpsim_gui_build_field} "unknown")
	endif()
endforeach()
execute_process(
	COMMAND git status --porcelain --untracked-files=normal -- gui
	WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
	OUTPUT_VARIABLE DPSIM_GUI_SOURCE_STATUS
	OUTPUT_STRIP_TRAILING_WHITESPACE
	ERROR_QUIET)
if(DPSIM_GUI_SOURCE_STATUS STREQUAL "")
	set(DPSIM_GUI_BUILD_MARKER "")
	set(DPSIM_GUI_SOURCE_STATE "clean")
else()
	set(DPSIM_GUI_BUILD_MARKER "*")
	set(DPSIM_GUI_SOURCE_STATE "modified")
endif()
if(WITH_GRAPHVIZ)
	target_compile_definitions(dpsim-gui PRIVATE DPSIM_GUI_WITH_GRAPHVIZ)
	target_include_directories(dpsim-gui PRIVATE ${GRAPHVIZ_INCLUDE_DIRS})
	list(APPEND DPSIM_GUI_GRAPHVIZ_LIBRARIES ${GRAPHVIZ_LIBRARIES})
endif()
if(APPLE)
	# A bundled executable lives in Contents/MacOS rather than <prefix>/bin.
	set(DPSIM_GUI_INSTALL_PREFIX_FROM_BINDIR "../../../")
	set(DPSIM_GUI_INSTALL_DATADIR_FROM_BINDIR
		"../../../${CMAKE_INSTALL_DATADIR}/dpsim")
else()
	file(RELATIVE_PATH DPSIM_GUI_INSTALL_PREFIX_FROM_BINDIR
		"${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_BINDIR}"
		"${CMAKE_INSTALL_PREFIX}")
	file(RELATIVE_PATH DPSIM_GUI_INSTALL_DATADIR_FROM_BINDIR
		"${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_BINDIR}"
		"${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_DATADIR}/dpsim")
endif()
target_compile_definitions(dpsim-gui PRIVATE
	DPSIM_GUI_VERSION="${DPSIM_VERSION}"
	DPSIM_GUI_BUILD_MARKER="${DPSIM_GUI_BUILD_MARKER}"
	DPSIM_GUI_SOURCE_STATE="${DPSIM_GUI_SOURCE_STATE}"
	DPSIM_BUILD_REVISION="${DPSIM_GIT_REV}"
	DPSIM_BUILD_BRANCH="${DPSIM_GIT_BRANCH}"
	DPSIM_BUILD_VARIANT="${DPSIM_VARIANT}"
	DPSIM_BUILD_DATE="${DPSIM_BUILD_DATE}"
	DPSIM_GUI_SYMBOL_DIR="${PROJECT_SOURCE_DIR}/dpsim-models/resources/Visuals"
	DPSIM_GUI_CXX_MANIFEST="${PROJECT_BINARY_DIR}/dpsim-cxx-examples-$<CONFIG>.json"
	DPSIM_GUI_BUILD_DIR="${PROJECT_BINARY_DIR}"
	DPSIM_GUI_DATA_DIR="${PROJECT_SOURCE_DIR}/gui/data"
	DPSIM_GUI_INSTALL_PREFIX_FROM_BINDIR="${DPSIM_GUI_INSTALL_PREFIX_FROM_BINDIR}"
	DPSIM_GUI_INSTALL_DATADIR_FROM_BINDIR="${DPSIM_GUI_INSTALL_DATADIR_FROM_BINDIR}"
	DPSIM_GUI_CMAKE_COMMAND="${CMAKE_COMMAND}"
	DPSIM_GUI_BUILD_CONFIG="$<CONFIG>"
)
target_link_libraries(dpsim-gui PRIVATE
	Qt6::Quick Qt6::QuickControls2 Qt6::Concurrent Qt6::Network
	Qt6::Svg ZLIB::ZLIB dpsim ${DPSIM_GUI_GRAPHVIZ_LIBRARIES})
if(APPLE)
	set_target_properties(dpsim-gui PROPERTIES
		INSTALL_RPATH "@executable_path/../Frameworks")
	if(DPSIM_GUI_BUNDLE_SHARED_DPSIM)
		set_target_properties(dpsim PROPERTIES INSTALL_RPATH "@loader_path")
	endif()
endif()
if(WIN32)
	# Build this as a desktop GUI application so launching it does not open a
	# second console window alongside the Qt window.
	set_target_properties(dpsim-gui PROPERTIES WIN32_EXECUTABLE TRUE)
elseif(APPLE)
	# Give macOS a conventional application bundle instead of a bare binary.
	enable_language(OBJCXX)
	find_library(DPSIM_GUI_APPKIT_FRAMEWORK AppKit REQUIRED)
	target_sources(dpsim-gui PRIVATE src/app/MacDockIcon.mm)
	target_link_libraries(dpsim-gui PRIVATE ${DPSIM_GUI_APPKIT_FRAMEWORK})
	set_target_properties(dpsim-gui PROPERTIES
		MACOSX_BUNDLE TRUE
		MACOSX_BUNDLE_BUNDLE_NAME "DPsim Power System Studio"
		MACOSX_BUNDLE_GUI_IDENTIFIER "org.dpsim.PowerSystemStudio"
		MACOSX_BUNDLE_ICON_FILE "dpsim-dock-v2.icns"
	)
	set_source_files_properties(assets/dpsim-dock-v2.icns PROPERTIES
		MACOSX_PACKAGE_LOCATION Resources)
	target_sources(dpsim-gui PRIVATE assets/dpsim-dock-v2.icns)
endif()
target_compile_features(dpsim-gui PRIVATE cxx_std_17)

# The blank-canvas EMT editor writes a concrete C++ case into the build tree,
# then builds this target on demand. CMake keeps the normal compiler flags and
# DPsim link dependencies for the generated model.
set(DPSIM_GUI_GENERATED_CASE_SOURCE
	"${CMAKE_CURRENT_BINARY_DIR}/GeneratedCanvasCase.cpp")
configure_file(src/canvas/GeneratedCanvasCase.cpp.in
	"${DPSIM_GUI_GENERATED_CASE_SOURCE}" COPYONLY)
add_executable(dpsim-gui-generated-case "${DPSIM_GUI_GENERATED_CASE_SOURCE}")
target_link_libraries(dpsim-gui-generated-case PRIVATE dpsim)
target_include_directories(dpsim-gui-generated-case PRIVATE
	${PROJECT_SOURCE_DIR}/dpsim/examples/cxx)
target_compile_options(dpsim-gui-generated-case PRIVATE ${DPSIM_CXX_FLAGS})
target_compile_features(dpsim-gui-generated-case PRIVATE cxx_std_17)
target_compile_definitions(dpsim-gui PRIVATE
	DPSIM_GUI_GENERATED_CASE_SOURCE="${DPSIM_GUI_GENERATED_CASE_SOURCE}"
	DPSIM_GUI_GENERATED_CASE_TARGET="dpsim-gui-generated-case"
	DPSIM_GUI_GENERATED_CASE_EXECUTABLE="$<TARGET_FILE:dpsim-gui-generated-case>")

include(cmake/GuiPackaging.cmake)

if(DPSIM_GUI_ENABLE_QML_TESTS)
	include(cmake/GuiTests.cmake)
endif()
