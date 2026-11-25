find_package(Qt6 6.5 REQUIRED COMPONENTS Quick QuickControls2 Concurrent Qml Network)
if(DPSIM_GUI_ENABLE_QML_TESTS)
	find_package(Qt6 6.5 REQUIRED COMPONENTS Test)
endif()

qt_standard_project_setup()
qt_policy(SET QTP0001 NEW)

qt_add_executable(dpsim-gui
	main.cpp
	GuiController.cpp
	GuiController.h
	GuiOutputRetention.cpp
	GuiOutputRetention.h
	SimulationErrorDetails.h
	SingleInstanceGuard.cpp
	SingleInstanceGuard.h
	GuiPaths.h
	NetworkValidator.cpp
	NetworkValidator.h
	SimulationAdapter.cpp
	DpsimPowerFlow.cpp
	DpsimPowerFlow.h
	DpsimNetworkRunner.cpp
	DpsimNetworkRunner.h
	DpsimIeee9Runner.h
	DpsimEmt3CaseGenerator.cpp
	DpsimEmt3CaseGenerator.h
	DpsimTopologyLayout.cpp
	DpsimTopologyLayout.h
	SvgSymbolImageProvider.cpp
	SvgSymbolImageProvider.h
	Emt3ComponentCatalog.cpp
	Emt3ComponentCatalog.h
	SimulationAdapter.h
)

qt_add_qml_module(dpsim-gui
	URI DPsim.Gui
	VERSION 1.0
	QML_FILES
		Main.qml
		EngineeringUnits.js
		SymbolImage.qml
		ResultPlot.qml
	RESOURCES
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

target_include_directories(dpsim-gui PRIVATE ${PROJECT_SOURCE_DIR}/dpsim/examples/cxx)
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
	Qt6::Quick Qt6::QuickControls2 Qt6::Concurrent Qt6::Network dpsim)
if(WIN32)
	# Build this as a desktop GUI application so launching it does not open a
	# second console window alongside the Qt window.
	set_target_properties(dpsim-gui PROPERTIES WIN32_EXECUTABLE TRUE)
elseif(APPLE)
	# Give macOS a conventional application bundle instead of a bare binary.
	set_target_properties(dpsim-gui PROPERTIES
		MACOSX_BUNDLE TRUE
		MACOSX_BUNDLE_BUNDLE_NAME "DPsim Power System Studio"
		MACOSX_BUNDLE_GUI_IDENTIFIER "org.dpsim.PowerSystemStudio"
	)
endif()
if(DPSIM_GUI_ENABLE_QML_TESTS)
	target_link_libraries(dpsim-gui PRIVATE Qt6::Test)
	target_compile_definitions(dpsim-gui PRIVATE DPSIM_GUI_ENABLE_QML_TESTS)
endif()
target_compile_features(dpsim-gui PRIVATE cxx_std_17)

# The blank-canvas EMT editor writes a concrete C++ case into the build tree,
# then builds this target on demand. CMake keeps the normal compiler flags and
# DPsim link dependencies for the generated model.
set(DPSIM_GUI_GENERATED_CASE_SOURCE
	"${CMAKE_CURRENT_BINARY_DIR}/GeneratedCanvasCase.cpp")
configure_file(GeneratedCanvasCase.cpp.in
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

install(TARGETS dpsim-gui
	RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} COMPONENT DPsimGUI
	BUNDLE DESTINATION . COMPONENT DPsimGUI)
if(WIN32 OR APPLE)
	qt_generate_deploy_qml_app_script(
		TARGET dpsim-gui
		OUTPUT_SCRIPT DPSIM_GUI_DEPLOY_SCRIPT)
	install(SCRIPT ${DPSIM_GUI_DEPLOY_SCRIPT} COMPONENT DPsimGUI)
endif()
if(EXISTS "${PROJECT_SOURCE_DIR}/dpsim-models/resources/Visuals")
	install(DIRECTORY ${PROJECT_SOURCE_DIR}/dpsim-models/resources/Visuals
		DESTINATION ${CMAKE_INSTALL_DATADIR}/dpsim
		COMPONENT DPsimGUI)
endif()
install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/data/
	DESTINATION ${CMAKE_INSTALL_DATADIR}/dpsim/gui-data
	COMPONENT DPsimGUI)
if(UNIX AND NOT APPLE)
	install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/dpsim-gui.desktop
		DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/applications
		COMPONENT DPsimGUI)
	install(FILES ${PROJECT_SOURCE_DIR}/docs/images/dpsim.png
		DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/icons/hicolor/400x400/apps
		RENAME dpsim.png
		COMPONENT DPsimGUI)
endif()
if(NOT DPSIM_BUILD_EXAMPLES)
	install(FILES "${PROJECT_BINARY_DIR}/dpsim-cxx-examples-$<CONFIG>.json"
		DESTINATION ${CMAKE_INSTALL_DATADIR}/dpsim
		RENAME dpsim-cxx-examples.json
		COMPONENT DPsimGUI)
endif()

if(DPSIM_GUI_ENABLE_QML_TESTS)
	set(DPSIM_GUI_VERIFIERS
		activity-severity
		benchmark-switching
		canvas-settings
		case-file-roundtrip
		cim-import
		component-drop
		csv-result-sampling
		emt3-canvas-ui
		ieee118-open
		inverter-setpoint-events
		layout-menus
		network-benchmarks
		plot-render-cache
		project-persistence
	simulation-error-details
		network-validator
		engineering-units
		undo-redo
		sequential-runs
		single-instance
		output-retention
		ieee9-emt-controller
		emt-simulation-matrix
		large-network-interactions
		plot-workspace
		symbol-assets
		theme-consistency
	)
	foreach(verifier IN LISTS DPSIM_GUI_VERIFIERS)
		add_test(NAME "dpsim-gui-${verifier}"
			COMMAND $<TARGET_FILE:dpsim-gui> "--verify-${verifier}")
		set_tests_properties("dpsim-gui-${verifier}" PROPERTIES
			ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
			TIMEOUT 240)
	endforeach()
endif()
