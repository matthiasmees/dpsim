find_package(Qt6 6.5 REQUIRED COMPONENTS Quick QuickControls2 Concurrent Qml Network Svg)
find_package(ZLIB REQUIRED)
if(DPSIM_GUI_ENABLE_QML_TESTS)
	find_package(Qt6 6.5 REQUIRED COMPONENTS Test)
endif()

qt_standard_project_setup()
qt_policy(SET QTP0001 NEW)

qt_add_executable(dpsim-gui
	main.cpp
	GuiPlatformIntegration.cpp
	GuiPlatformIntegration.h
	GuiCanvasZoomShortcutFilter.cpp
	GuiCanvasZoomShortcutFilter.h
	GuiTextInputEscapeFilter.cpp
	GuiTextInputEscapeFilter.h
	GuiController.cpp
	CimCanvasVerifier.cpp
	CimCanvasVerifier.h
	GuiControllerExamples.cpp
	GuiControllerUiSettings.cpp
	GuiControllerResults.cpp
	GuiControllerProject.cpp
	GuiControllerInterchange.cpp
	GuiControllerSimulation.cpp
	GuiControllerLayout.cpp
	GuiControllerCanvas.cpp
	GuiControllerComponents.cpp
	GuiControllerParameters.cpp
	GuiControllerEvents.cpp
	GuiControllerDocument.cpp
	GuiLayoutConfiguration.h
	GuiModelIdentifiers.h
	GuiController.h
	GuiCimDemoCatalog.cpp
	GuiCimDemoCatalog.h
	ComponentParameterEditor.cpp
	ComponentParameterEditor.h
	CanvasEventEditor.cpp
	CanvasEventEditor.h
	SimulationEventSupport.cpp
	SimulationEventSupport.h
	GuiCppExamplePreviewWorkspace.cpp
	GuiCppExamplePreviewWorkspace.h
	GuiCsvLineReader.cpp
	GuiCsvLineReader.h
	GuiProcessControl.cpp
	GuiProcessControl.h
	GuiProcessOutputCapture.cpp
	GuiProcessOutputCapture.h
	GuiOutputRetention.cpp
	GuiOutputRetention.h
	GuiOutputRetentionVerifier.cpp
	GuiOutputRetentionVerifier.h
	SimulationErrorDetails.h
	SingleInstanceGuard.cpp
	SingleInstanceGuard.h
	SingleInstanceVerifier.cpp
	SingleInstanceVerifier.h
	GuiPaths.h
	GuiCsvExport.cpp
	GuiCsvExport.h
	GuiResultCsvExport.cpp
	GuiResultCsvExport.h
	GuiPlotImageExport.cpp
	GuiPlotImageExport.h
	GuiSettingsStore.cpp
	GuiSettingsStore.h
	GuiZipArchive.cpp
	GuiZipArchive.h
	GuiProjectDocument.cpp
	GuiProjectDocument.h
	GuiProjectAttachments.cpp
	GuiProjectAttachments.h
	GuiProjectStore.cpp
	GuiProjectStore.h
	GuiPlotRunSnapshots.cpp
	GuiPlotRunSnapshots.h
	LoggingSettingsVerifier.cpp
	LoggingSettingsVerifier.h
	LoggingBehaviorVerifier.cpp
	LoggingBehaviorVerifier.h
	NetworkLibraryStore.cpp
	NetworkLibraryStore.h
	NetworkValidator.cpp
	NetworkValidator.h
	NetworkValidatorVerifier.cpp
	NetworkValidatorVerifier.h
	SimulationAdapter.cpp
	GuiSimulationPreflight.cpp
	GuiSimulationPreflight.h
	GuiTimeSeriesCsvReader.cpp
	GuiTimeSeriesCsvReader.h
	DpsimPowerFlow.cpp
	DpsimPowerFlow.h
	DpsimNetworkCaseSpec.cpp
	DpsimNetworkCaseSpec.h
	DpsimNetworkPowerFlow.cpp
	DpsimNetworkPowerFlow.h
	DpsimNetworkCallbackEvent.h
	DpsimNetworkDpRunner.cpp
	DpsimNetworkDpRunner.h
	DpsimNetworkEmtRunner.cpp
	DpsimNetworkEmtRunner.h
	DpsimNetworkResultReader.cpp
	DpsimNetworkResultReader.h
	DpsimNetworkRunPolicy.cpp
	DpsimNetworkRunPolicy.h
	DpsimExternalSimulationRunner.cpp
	DpsimExternalSimulationRunner.h
	DpsimNetworkRunner.cpp
	DpsimNetworkRunner.h
	Emt3CanvasUiVerifier.cpp
	Emt3CanvasUiVerifier.h
	EmtSimulationMatrixVerifier.cpp
	EmtSimulationMatrixVerifier.h
	DpsimSimulationVerifier.cpp
	DpsimSimulationVerifier.h
	EngineeringUnitsVerifier.cpp
	EngineeringUnitsVerifier.h
	ProjectPersistenceVerifier.cpp
	ProjectPersistenceVerifier.h
	DpsimIeee9NetworkAdapter.cpp
	DpsimIeee9NetworkAdapter.h
	DpsimCppExampleIntegration.cpp
	DpsimCppExampleIntegration.h
	GuiCppExampleExport.cpp
	GuiCppExampleExport.h
	GuiCimArchiveImport.cpp
	GuiCimArchiveImport.h
	GuiCimImportJob.cpp
	GuiCimImportJob.h
	GuiCppExampleImport.cpp
	GuiCppExampleImport.h
	DpsimCppNetworkAdapter.cpp
	DpsimCppNetworkAdapter.h
	DpsimCimExporter.cpp
	DpsimCimExporter.h
	DpsimCimRdfReader.cpp
	DpsimCimRdfReader.h
	DpsimCimNetworkAdapter.cpp
	DpsimCimNetworkAdapter.h
	DpsimIeee9Runner.h
	DpsimEmt3CaseGenerator.cpp
	DpsimEmt3CaseGenerator.h
	DpsimTopologyLayout.cpp
	DpsimTopologyLayout.h
	ComponentGeometry.h
	SvgSymbolImageProvider.cpp
	SvgSymbolImageProvider.h
	Emt3ComponentCatalog.cpp
	Emt3ComponentCatalog.h
	ComponentModelRegistry.cpp
	ComponentModelRegistry.h
	SimulationAdapter.h
)
if(DPSIM_GUI_ENABLE_QML_PROFILING)
	set_property(TARGET dpsim-gui PROPERTY QT_ENABLE_QML_DEBUG ON)
	target_compile_definitions(dpsim-gui PRIVATE DPSIM_GUI_ENABLE_QML_PROFILING)
endif()
if(DPSIM_GUI_ENABLE_QML_TESTS)
	target_sources(dpsim-gui PRIVATE
		ComponentDropVerifier.cpp
		ComponentDropVerifier.h
		ComponentPortConnectionVerifier.cpp
		ComponentPortConnectionVerifier.h
		LayoutZoomStressVerifier.cpp
		LayoutZoomStressVerifier.h
		LargeNetworkInteractionsVerifier.cpp
		LargeNetworkInteractionsVerifier.h
		UndoRedoVerifier.cpp
		UndoRedoVerifier.h
		ThemeConsistencyVerifier.cpp
		ThemeConsistencyVerifier.h
		PlotRenderCacheVerifier.cpp
		PlotRenderCacheVerifier.h
		CsvResultSamplingVerifier.cpp
		CsvResultSamplingVerifier.h
		SequentialRunsVerifier.cpp
		SequentialRunsVerifier.h)
endif()
qt_add_qml_module(dpsim-gui
	URI DPsim.Gui
	VERSION 1.0
	QML_FILES
		Main.qml
		ApplicationTheme.qml
		ApplicationActions.qml
		ProjectDialogs.qml
		ProjectDocumentActionState.qml
		ApplicationHeader.qml
		CanvasContextMenus.qml
		ComponentPalettePanel.qml
		NetworkCanvasView.qml
		CanvasEditingState.qml
		CanvasViewportState.qml
		CanvasGeometryState.qml
		CanvasSelectionState.qml
	NetworkRunEligibility.qml
		CanvasConnectionState.qml
		PropertiesEditor.qml
		PropertiesEditorState.qml
		NetworkLibraryWindow.qml
		ParameterTableWindow.qml
		ParameterTableState.qml
		ParameterTableModel.js
		CanvasModel.js
		PlotWorkspaceWindow.qml
		PlotWorkspaceState.qml
		ProjectWorkspaceState.qml
		PlotResultState.qml
		LoggingSettingsPopup.qml
		SimulationSettingsPopup.qml
		ScheduledEventsPopup.qml
		ScheduledEventsState.qml
		ResultsDock.qml
		EngineeringUnits.js
		SymbolImage.qml
		ResultPlot.qml
	RESOURCES
		assets/README.md
		assets/dpsim_icon_dark.png
		assets/dpsim_icon_light.png
		assets/symbols.json
		assets/ac_source_horizontal.svg
		assets/ac_source_vertical.svg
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

target_include_directories(dpsim-gui PRIVATE ${PROJECT_SOURCE_DIR}/dpsim/examples/cxx)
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
	target_sources(dpsim-gui PRIVATE MacDockIcon.mm)
	target_link_libraries(dpsim-gui PRIVATE ${DPSIM_GUI_APPKIT_FRAMEWORK})
	set_target_properties(dpsim-gui PROPERTIES
		MACOSX_BUNDLE TRUE
		MACOSX_BUNDLE_BUNDLE_NAME "DPsim Power System Studio"
		MACOSX_BUNDLE_GUI_IDENTIFIER "org.dpsim.PowerSystemStudio"
		MACOSX_BUNDLE_ICON_FILE "dpsim-dock-v2.icns"
	)
	set_source_files_properties(dpsim-dock-v2.icns PROPERTIES
		MACOSX_PACKAGE_LOCATION Resources)
	target_sources(dpsim-gui PRIVATE dpsim-dock-v2.icns)
endif()
if(DPSIM_GUI_ENABLE_QML_TESTS)
	add_executable(dpsim-gui-network-library-store-tests
		NetworkLibraryStoreTests.cpp
		NetworkLibraryStore.cpp
		NetworkLibraryStore.h)
	target_link_libraries(dpsim-gui-network-library-store-tests PRIVATE
		Qt6::Core)
	target_compile_features(dpsim-gui-network-library-store-tests
		PRIVATE cxx_std_17)
	add_test(NAME dpsim-gui-network-library-store
		COMMAND $<TARGET_FILE:dpsim-gui-network-library-store-tests>)
	set_tests_properties(dpsim-gui-network-library-store PROPERTIES TIMEOUT 30)
	add_executable(dpsim-gui-zip-archive-tests
		GuiZipArchiveTests.cpp
		GuiZipArchive.cpp
		GuiZipArchive.h)
	target_link_libraries(dpsim-gui-zip-archive-tests PRIVATE
		Qt6::Core Qt6::Test ZLIB::ZLIB)
	target_compile_features(dpsim-gui-zip-archive-tests PRIVATE cxx_std_17)
	add_test(NAME dpsim-gui-zip-archive
		COMMAND $<TARGET_FILE:dpsim-gui-zip-archive-tests>)
	set_tests_properties(dpsim-gui-zip-archive PROPERTIES TIMEOUT 30)
	add_executable(dpsim-gui-project-document-tests
		GuiProjectDocumentTests.cpp
		GuiProjectDocument.cpp
		GuiProjectDocument.h)
	target_link_libraries(dpsim-gui-project-document-tests PRIVATE Qt6::Core)
	target_compile_features(dpsim-gui-project-document-tests PRIVATE cxx_std_17)
	add_test(NAME dpsim-gui-project-document
		COMMAND $<TARGET_FILE:dpsim-gui-project-document-tests>)
	set_tests_properties(dpsim-gui-project-document PROPERTIES TIMEOUT 30)
	add_executable(dpsim-gui-paths-tests GuiPathsTests.cpp GuiPaths.h)
	target_link_libraries(dpsim-gui-paths-tests PRIVATE Qt6::Core Qt6::Test)
	target_compile_features(dpsim-gui-paths-tests PRIVATE cxx_std_17)
	target_compile_definitions(dpsim-gui-paths-tests PRIVATE
		DPSIM_GUI_BUILD_DIR="${PROJECT_BINARY_DIR}"
		DPSIM_GUI_DATA_DIR="${PROJECT_SOURCE_DIR}/gui/data"
		DPSIM_GUI_INSTALL_DATADIR_FROM_BINDIR="${DPSIM_GUI_INSTALL_DATADIR_FROM_BINDIR}"
		DPSIM_GUI_INSTALL_PREFIX_FROM_BINDIR="${DPSIM_GUI_INSTALL_PREFIX_FROM_BINDIR}"
		DPSIM_GUI_SYMBOL_DIR="${PROJECT_SOURCE_DIR}/dpsim-models/resources/Visuals")
	add_test(NAME dpsim-gui-paths COMMAND $<TARGET_FILE:dpsim-gui-paths-tests>)
	set_tests_properties(dpsim-gui-paths PROPERTIES TIMEOUT 30)
	add_executable(dpsim-gui-csv-export-tests
		GuiCsvExportTests.cpp
		GuiCsvExport.cpp
		GuiCsvExport.h
		GuiResultCsvExport.cpp
		GuiResultCsvExport.h)
	target_link_libraries(dpsim-gui-csv-export-tests PRIVATE Qt6::Core Qt6::Test)
	target_compile_features(dpsim-gui-csv-export-tests PRIVATE cxx_std_17)
	add_test(NAME dpsim-gui-csv-export
		COMMAND $<TARGET_FILE:dpsim-gui-csv-export-tests>)
	set_tests_properties(dpsim-gui-csv-export PROPERTIES TIMEOUT 30)
	add_executable(dpsim-gui-process-output-capture-tests
		GuiProcessOutputCaptureTests.cpp
		GuiProcessOutputCapture.cpp
		GuiProcessOutputCapture.h)
	target_link_libraries(dpsim-gui-process-output-capture-tests PRIVATE
		Qt6::Core Qt6::Test)
	target_compile_features(dpsim-gui-process-output-capture-tests PRIVATE
		cxx_std_17)
	add_test(NAME dpsim-gui-process-output-capture
		COMMAND $<TARGET_FILE:dpsim-gui-process-output-capture-tests>)
	set_tests_properties(dpsim-gui-process-output-capture PROPERTIES TIMEOUT 30)
	add_executable(dpsim-gui-time-series-csv-reader-tests
		GuiTimeSeriesCsvReaderTests.cpp
		GuiTimeSeriesCsvReader.cpp
		GuiTimeSeriesCsvReader.h)
	target_link_libraries(dpsim-gui-time-series-csv-reader-tests PRIVATE
		Qt6::Core Qt6::Test)
	target_compile_features(dpsim-gui-time-series-csv-reader-tests PRIVATE
		cxx_std_17)
	add_test(NAME dpsim-gui-time-series-csv-reader
		COMMAND $<TARGET_FILE:dpsim-gui-time-series-csv-reader-tests>)
	set_tests_properties(dpsim-gui-time-series-csv-reader PROPERTIES TIMEOUT 30)
	add_executable(dpsim-gui-settings-store-tests
		GuiSettingsStoreTests.cpp
		GuiSettingsStore.cpp
		GuiSettingsStore.h)
	target_link_libraries(dpsim-gui-settings-store-tests PRIVATE
		Qt6::Core Qt6::Test)
	target_compile_features(dpsim-gui-settings-store-tests PRIVATE cxx_std_17)
	add_test(NAME dpsim-gui-settings-store
		COMMAND $<TARGET_FILE:dpsim-gui-settings-store-tests>)
	set_tests_properties(dpsim-gui-settings-store PROPERTIES TIMEOUT 30)
	add_executable(dpsim-gui-network-source-adapter-tests
		DpsimIeee9NetworkAdapterTests.cpp
		DpsimIeee9NetworkAdapter.cpp
		DpsimIeee9NetworkAdapter.h)
	target_link_libraries(dpsim-gui-network-source-adapter-tests PRIVATE
		Qt6::Core Qt6::Test)
	target_compile_features(dpsim-gui-network-source-adapter-tests PRIVATE
		cxx_std_17)
	add_test(NAME dpsim-gui-network-source-adapter
		COMMAND $<TARGET_FILE:dpsim-gui-network-source-adapter-tests>)
	set_tests_properties(dpsim-gui-network-source-adapter PROPERTIES TIMEOUT 30)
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
install(FILES ${PROJECT_SOURCE_DIR}/LICENSE
	DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/dpsim
	COMPONENT DPsimGUI)
install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/THIRD_PARTY_NOTICES.md
	DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/dpsim
	COMPONENT DPsimGUI)
if(WIN32)
	qt_generate_deploy_qml_app_script(
		TARGET dpsim-gui
		OUTPUT_SCRIPT DPSIM_GUI_DEPLOY_SCRIPT)
	install(SCRIPT ${DPSIM_GUI_DEPLOY_SCRIPT} COMPONENT DPsimGUI)
elseif(APPLE)
	find_program(DPSIM_GUI_MACDEPLOYQT macdeployqt REQUIRED)
	find_program(DPSIM_GUI_QTPATHS qtpaths6 REQUIRED)
	foreach(qt_query QT_INSTALL_LIBS QT_INSTALL_QML)
	execute_process(
		COMMAND "${DPSIM_GUI_QTPATHS}" --query "${qt_query}"
		OUTPUT_VARIABLE "DPSIM_GUI_${qt_query}"
		OUTPUT_STRIP_TRAILING_WHITESPACE
		RESULT_VARIABLE "DPSIM_GUI_${qt_query}_RESULT")
		if(NOT DPSIM_GUI_${qt_query}_RESULT EQUAL 0)
			message(FATAL_ERROR "Could not query Qt path ${qt_query}")
		endif()
	endforeach()
	set(DPSIM_GUI_MACOS_DEPLOY_LIBPATHS)
	get_filename_component(DPSIM_GUI_QT_BIN_DIR
		"${DPSIM_GUI_MACDEPLOYQT}" DIRECTORY)
	get_filename_component(DPSIM_GUI_QT_PREFIX
		"${DPSIM_GUI_QT_BIN_DIR}" DIRECTORY)
	list(APPEND DPSIM_GUI_MACOS_DEPLOY_LIBPATHS
		"-libpath=${DPSIM_GUI_QT_PREFIX}/lib"
		"-libpath=${DPSIM_GUI_QT_INSTALL_LIBS}")
	foreach(library IN LISTS GRAPHVIZ_LIBRARIES)
		get_filename_component(library_directory "${library}" DIRECTORY)
		list(APPEND DPSIM_GUI_MACOS_DEPLOY_LIBPATHS
			"-libpath=${library_directory}")
	endforeach()
	if(WITH_GRAPHVIZ AND GRAPHVIZ_LIBRARIES)
		list(GET GRAPHVIZ_LIBRARIES 0 DPSIM_GUI_GRAPHVIZ_LIBRARY)
		get_filename_component(DPSIM_GUI_GRAPHVIZ_LIBRARY_DIR
			"${DPSIM_GUI_GRAPHVIZ_LIBRARY}" DIRECTORY)
		set(DPSIM_GUI_GRAPHVIZ_PLUGIN_DIR
			"${DPSIM_GUI_GRAPHVIZ_LIBRARY_DIR}/graphviz")
		list(APPEND DPSIM_GUI_MACOS_DEPLOY_LIBPATHS
			"-libpath=${DPSIM_GUI_GRAPHVIZ_PLUGIN_DIR}")
	endif()
	foreach(target spdlog::spdlog fmt::fmt)
		if(TARGET "${target}")
			foreach(configuration RELEASE RELWITHDEBINFO DEBUG NOCONFIG)
				get_target_property(library "${target}"
					"IMPORTED_LOCATION_${configuration}")
				if(library)
					get_filename_component(library_directory "${library}" DIRECTORY)
					list(APPEND DPSIM_GUI_MACOS_DEPLOY_LIBPATHS
						"-libpath=${library_directory}")
					break()
				endif()
			endforeach()
		endif()
	endforeach()
	list(REMOVE_DUPLICATES DPSIM_GUI_MACOS_DEPLOY_LIBPATHS)
	set(DPSIM_GUI_MACOS_DEPLOY_SCRIPT
		"${CMAKE_CURRENT_BINARY_DIR}/DeployMacOSBundle.cmake")
	configure_file(DeployMacOSBundle.cmake.in
		"${DPSIM_GUI_MACOS_DEPLOY_SCRIPT}" @ONLY)
	install(SCRIPT "${DPSIM_GUI_MACOS_DEPLOY_SCRIPT}" COMPONENT DPsimGUI)
endif()
if(EXISTS "${PROJECT_SOURCE_DIR}/dpsim-models/resources/Visuals")
	install(DIRECTORY ${PROJECT_SOURCE_DIR}/dpsim-models/resources/Visuals
		DESTINATION ${CMAKE_INSTALL_DATADIR}/dpsim
		COMPONENT DPsimGUI)
endif()
install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/data/
	DESTINATION ${CMAKE_INSTALL_DATADIR}/dpsim/gui-data
	COMPONENT DPsimGUI)
if(APPLE)
	# Keep built-in network demos and layout caches with the app so moving the
	# bundle does not make the example picker depend on a sibling share folder.
	install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/assets/dpsim_icon_dark.png
		DESTINATION dpsim-gui.app/Contents/Resources
		COMPONENT DPsimGUI)
	install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/data/
		DESTINATION dpsim-gui.app/Contents/Resources/gui-data
		COMPONENT DPsimGUI)
endif()
if(UNIX AND NOT APPLE)
	install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/dpsim-gui.desktop
		DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/applications
		COMPONENT DPsimGUI)
	install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/assets/dpsim_icon_light.png
		DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/icons/hicolor/1024x1024/apps
		RENAME dpsim.png
		COMPONENT DPsimGUI)
endif()
if(NOT DPSIM_BUILD_EXAMPLES)
	if(APPLE)
		install(FILES "${PROJECT_BINARY_DIR}/dpsim-cxx-examples-$<CONFIG>.json"
			DESTINATION dpsim-gui.app/Contents/Resources
			RENAME dpsim-cxx-examples.json
			COMPONENT DPsimGUI)
	else()
		install(FILES "${PROJECT_BINARY_DIR}/dpsim-cxx-examples-$<CONFIG>.json"
			DESTINATION ${CMAKE_INSTALL_DATADIR}/dpsim
			RENAME dpsim-cxx-examples.json
			COMPONENT DPsimGUI)
	endif()
endif()

if(DPSIM_GUI_ENABLE_QML_TESTS)
	set(DPSIM_GUI_VERIFIERS
		activity-severity
		benchmark-switching
		busbar-bend
		canvas-settings
		case-file-roundtrip
		cpp-readonly-import
		cim-import
		component-drop
		csv-result-sampling
		emt3-canvas-ui
		ieee118-open
		inverter-setpoint-events
		layout-persistence
		layout-zoom-stress
		layout-menus
		component-port-connection
		logging-checkbox
		logging-settings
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
		power-flow-roles
		symbol-assets
		theme-consistency
		ssn-rlc-pf
		cpp-import-export
	)
	foreach(verifier IN LISTS DPSIM_GUI_VERIFIERS)
		add_test(NAME "dpsim-gui-${verifier}"
			COMMAND $<TARGET_FILE:dpsim-gui> "--verify-${verifier}")
		set_tests_properties("dpsim-gui-${verifier}" PROPERTIES
			ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
			TIMEOUT 240)
	endforeach()
	set_tests_properties(dpsim-gui-layout-zoom-stress PROPERTIES RUN_SERIAL TRUE)
	# The network benchmark includes repeated IEEE118 DP/EMT event runs; on
	# slower native runners these numerical regressions can exceed four minutes.
	set_tests_properties(dpsim-gui-network-benchmarks PROPERTIES TIMEOUT 480)
	add_test(NAME dpsim-gui-cpp-import-path
		COMMAND $<TARGET_FILE:dpsim-gui> "--verify-cpp-import-path")
	set_tests_properties(dpsim-gui-cpp-import-path PROPERTIES
		ENVIRONMENT "QT_QPA_PLATFORM=offscreen;DPSIM_GUI_TEST_CPP_PATH=${CMAKE_SOURCE_DIR}/dpsim/examples/cxx/Imported/ieee9_roundtrip.cpp"
		TIMEOUT 120)
	add_test(NAME dpsim-gui-dp-ph3-ssn-smoke
		COMMAND $<TARGET_FILE:dpsim-gui> "--run-dp-ph3-ssn-smoke")
	set_tests_properties(dpsim-gui-dp-ph3-ssn-smoke PROPERTIES
		ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
		TIMEOUT 240)
	add_test(NAME dpsim-gui-canvas-multidomain-smoke
		COMMAND $<TARGET_FILE:dpsim-gui> "--run-canvas-multidomain-smoke")
	set_tests_properties(dpsim-gui-canvas-multidomain-smoke PROPERTIES
		ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
		TIMEOUT 300)
	foreach(case_number IN ITEMS 9 39 118)
		add_test(NAME "dpsim-gui-cim-canvas-ieee${case_number}"
			COMMAND $<TARGET_FILE:dpsim-gui> "--verify-cim-canvas"
				"${CMAKE_CURRENT_SOURCE_DIR}/data/demo-ieee${case_number}.xml")
		set_tests_properties("dpsim-gui-cim-canvas-ieee${case_number}"
			PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 300)
		add_test(NAME "dpsim-gui-cim-import-ieee${case_number}"
			COMMAND $<TARGET_FILE:dpsim-gui> "--verify-cim-import"
				"${CMAKE_CURRENT_SOURCE_DIR}/data/demo-ieee${case_number}.xml")
		set_tests_properties("dpsim-gui-cim-import-ieee${case_number}"
			PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 240)
		foreach(domain IN ITEMS DP EMT)
			string(TOLOWER "${domain}" domain_lower)
			add_test(NAME "dpsim-gui-cim-${domain_lower}-pf-initialization-ieee${case_number}"
				COMMAND $<TARGET_FILE:dpsim-gui>
					"--verify-cim-run" "${domain}"
					"${CMAKE_CURRENT_SOURCE_DIR}/data/demo-ieee${case_number}.xml"
					"--check-pf-initialized-dynamic")
			set_tests_properties("dpsim-gui-cim-${domain_lower}-pf-initialization-ieee${case_number}"
				PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 300)
		endforeach()
		add_test(NAME "dpsim-gui-cim-pf-reference-ieee${case_number}"
			COMMAND $<TARGET_FILE:dpsim-gui>
				"--verify-cim-run" PF
				"${CMAKE_CURRENT_SOURCE_DIR}/data/demo-ieee${case_number}.xml"
				"--expect-pf-reference" "${case_number}")
		set_tests_properties("dpsim-gui-cim-pf-reference-ieee${case_number}"
			PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 240)
	endforeach()
	add_test(NAME dpsim-gui-cim-parameter-overview-ieee118
		COMMAND $<TARGET_FILE:dpsim-gui> "--verify-cim-canvas"
			"${CMAKE_CURRENT_SOURCE_DIR}/data/demo-ieee118.xml")
	set_tests_properties(dpsim-gui-cim-parameter-overview-ieee118 PROPERTIES
		ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 240)
	# Keep every verifier and its subprocesses away from desktop preferences
	# and app data. Each CTest case gets its own directory on all platforms.
	get_property(DPSIM_GUI_TESTS DIRECTORY PROPERTY TESTS)
	foreach(gui_test IN LISTS DPSIM_GUI_TESTS)
		set_property(TEST "${gui_test}" APPEND PROPERTY ENVIRONMENT
			"DPSIM_GUI_TEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}/test-state/${gui_test}")
	endforeach()
endif()
