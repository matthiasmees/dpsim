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

qt_add_executable(dpsim-gui
	main.cpp
	GuiPreControllerCommandDispatcher.cpp
	GuiPreControllerCommandDispatcher.h
	GuiControllerStartupDispatcher.cpp
	GuiControllerStartupDispatcher.h
	GuiBenchmarkLayoutCommand.cpp
	GuiBenchmarkLayoutCommand.h
	CanvasSettingsVerifier.cpp
	CanvasSettingsVerifier.h
	GuiPlatformIntegration.cpp
	GuiPlatformIntegration.h
	GuiCanvasZoomShortcutFilter.cpp
	GuiCanvasZoomShortcutFilter.h
	GuiTextInputEscapeFilter.cpp
	GuiTextInputEscapeFilter.h
	GuiController.cpp
	GuiDefaultNetworkConfiguration.cpp
	GuiDefaultNetworkConfiguration.h
	GuiCaseFileRoundTripVerifier.cpp
	GuiCaseFileRoundTripVerifier.h
	GuiSimRerunVerifier.cpp
	GuiSimRerunVerifier.h
	CimCanvasVerifier.cpp
	CimSimulationVerifier.cpp
	GuiCimLayoutCacheCommand.cpp
	GuiSymbolAssetsVerifier.cpp
	InProcessEmtCanvasVerifier.cpp
	PowerFlowRolesVerifier.cpp
	CimCanvasVerifier.h
	CimSimulationVerifier.h
	GuiCimLayoutCacheCommand.h
	GuiSymbolAssetsVerifier.h
	InProcessEmtCanvasVerifier.h
	PowerFlowRolesVerifier.h
	CimImportVerifier.cpp
	CimImportVerifier.h
	GuiControllerExamples.cpp
	GuiControllerUiSettings.cpp
	GuiControllerResults.cpp
	GuiControllerProject.cpp
	GuiControllerCppInterchange.cpp
	GuiControllerCimInterchange.cpp
	GuiControllerSimulation.cpp
	GuiControllerSimulationCompletion.cpp
	GuiSimulationCommandDispatcher.cpp
	GuiQmlVerificationDispatcher.cpp
	GuiQmlVerificationDispatcher.h
	GuiRunCaseCommand.cpp
	GuiCppExampleCommandDispatcher.cpp
	GuiCppResultPersistenceVerifier.cpp
	GuiCppResultPersistenceVerifier.h
	GuiControllerLayout.cpp
	GuiLayoutOrientation.cpp
	GuiLayoutResultApplier.cpp
	GuiLayoutOrientation.h
	GuiControllerTopologyPreview.cpp
	GuiControllerCanvas.cpp
	GuiControllerComponentConstruction.cpp
	GuiControllerComponentActions.cpp
	GuiControllerComponentLayout.cpp
	GuiControllerComponentOrientation.cpp
	GuiControllerCppTopology.cpp
	GuiControllerParameters.cpp
	GuiControllerEvents.cpp
	GuiControllerDocument.cpp
	GuiControllerModel.cpp
	GuiLayoutConfiguration.h
	GuiModelIdentifiers.h
	GuiModelSessionState.h
	GuiEditHistoryState.h
	GuiControllerLongOperationState.h
	GuiControllerFeedbackState.h
	GuiPlotWorkspaceState.h
	GuiController.h
	GuiSourceCatalogState.h
	GuiSourceCatalogState.cpp
	GuiCppExampleCatalog.h
	GuiCppExampleCatalog.cpp
	GuiProjectSessionState.h
	GuiSimulationRunState.h
	GuiSimulationResultState.h
	GuiTopologyLayoutState.h
	GuiUiPreferencesState.h
	GuiCimDemoCatalog.cpp
	GuiCimDemoCatalog.h
	ComponentParameterEditor.cpp
	ComponentParameterEditor.h
	CanvasComponentParameterEditor.cpp
	CanvasComponentParameterEditor.h
	CimTransformerParameterEditor.cpp
	CimTransformerParameterEditor.h
	Ieee9BaseComponentParameterEditor.cpp
	Ieee9BaseComponentParameterEditor.h
	EditableNetworkParameterEditor.cpp
	EditableNetworkParameterEditor.h
	CanvasEventEditor.cpp
	CanvasEventEditor.h
	SimulationEventSupport.cpp
	SimulationEventSupport.h
	GuiCppExamplePreviewWorkspace.cpp
	GuiCppExamplePreviewWorkspace.h
	GuiCsvLineReader.cpp
	GuiCsvLineReader.h
	GuiPlatformMetrics.cpp
	GuiPlatformMetrics.h
	GuiProcessControl.cpp
	GuiProcessControl.h
	GuiProcessEnvironment.cpp
	GuiProcessEnvironment.h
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
	GuiPaths.cpp
	GuiPaths.h
	GuiQmlTestSupport.h
	GuiCsvExport.cpp
	GuiCsvExport.h
	GuiSignalMetadata.cpp
	GuiSignalMetadata.h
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
	DpsimIeee9Runner.cpp
	DpsimIeee9Runner.h
	DpsimNetworkCaseSpec.cpp
	DpsimNetworkCaseSpec.h
	DpsimNetworkCaseValidation.cpp
	DpsimNetworkCaseValidation.h
	DpsimNetworkPowerFlow.cpp
	DpsimNetworkSpRunner.cpp
	DpsimNetworkSpRunnerVerifier.cpp
	DpsimNetworkDcEmtRunner.cpp
	DpsimNetworkDcDpRunner.cpp
	DpsimNetworkDcPowerFlow.cpp
	DpsimNetworkDcDpRunnerVerifier.cpp
	DpsimNetworkDcEmtRunnerVerifier.cpp
	DpsimNetworkPowerFlow.h
	DpsimNetworkCallbackEvent.h
	DpsimNetworkDpRunner.cpp
	DpsimNetworkDpRunner.h
	DpsimNetworkEmtRunner.cpp
	DpsimNetworkEmtRunner.h
	DpsimNetworkResultReader.cpp
	DpsimNetworkResultReader.h
	DpsimNetworkSignalNaming.cpp
	DpsimNetworkSignalNaming.h
	DpsimNetworkRunPolicy.cpp
	DpsimNetworkRunPolicy.h
	DpsimNetworkEventScheduling.h
	DpsimExternalSimulationRunner.cpp
	DpsimCppExampleRunner.cpp
	DpsimCppExamplePreviewRunner.cpp
	DpsimCppExamplePreviewRunner.h
	DpsimExternalSimulationRunner.h
	DpsimCppExampleRunner.h
	DpsimNetworkRunner.cpp
	CanvasMultiDomainSmokeCommand.cpp
	CanvasMultiDomainSmokeCommand.h
	CanvasPvGeneratorSmokeCommand.cpp
	CanvasPvGeneratorSmokeCommand.h
	InductionMotorTripRegression.cpp
	InductionMotorTripRegression.h
	Emt3GroundSmokeCommand.cpp
	Emt3GroundSmokeCommand.h
	BlankEmt3SmokeCommand.cpp
	BlankEmt3SmokeCommand.h
	BlankEmt3TransformerSmokeCommand.cpp
	BlankEmt3TransformerSmokeCommand.h
	DpsimPh3SsnSmokeCommand.cpp
	DpsimPh3SsnSmokeCommand.h
	DpsimNetworkRunner.h
	Emt3CanvasUiVerifier.cpp
	Emt3CanvasUiVerifier.h
	EmtSimulationMatrixVerifier.cpp
	EmtSimulationMatrixVerifier.h
	DpsimSimulationVerifier.cpp
	DpsimSimulationVerifier.h
	DpsimGfmStabilityVerifier.cpp
	DpsimGfmStabilityVerifier.h
	DpsimNetworkBenchmarkVerifier.cpp
	DpsimNetworkBenchmarkVerifier.h
	Ieee118OpenVerifier.cpp
	Ieee118OpenVerifier.h
	Ieee9EditsVerifier.cpp
	Ieee9EditsVerifier.h
	InverterSetpointEventsVerifier.cpp
	InverterSetpointEventsVerifier.h
	EngineeringUnitsVerifier.cpp
	EngineeringUnitsVerifier.h
	ProjectPersistenceVerifier.cpp
	ProjectPersistenceVerifier.h
	LayoutPersistenceVerifier.cpp
	LayoutPersistenceVerifier.h
	RecoverySnapshotVerifier.cpp
	RecoverySnapshotVerifier.h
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
	DpsimCimProfileAssessment.cpp
	DpsimCimProfileAssessment.h
	DpsimCimNetworkAdapter.cpp
	DpsimCimNetworkAdapter.h
	DpsimEmt3CaseGenerator.cpp
	DpsimEmt3CaseGenerator.h
	DpsimEmt3CaseValidator.cpp
	DpsimEmt3CaseValidator.h
	DpsimEmt3BranchValidator.cpp
	DpsimEmt3BranchValidator.h
	DpsimEmt3GeneratorValidator.cpp
	DpsimEmt3GeneratorValidator.h
	DpsimEmt3InverterValidator.cpp
	DpsimEmt3InverterValidator.h
	DpsimEmt3PassiveLoadValidator.cpp
	DpsimEmt3PassiveLoadValidator.h
	DpsimEmt3TopologyValidator.cpp
	DpsimEmt3TopologyValidator.h
	DpsimEmt3BranchSourceGenerator.cpp
	DpsimEmt3BranchSourceGenerator.h
	DpsimEmt3CaseModel.h
	DpsimEmt3EventSourceGenerator.cpp
	DpsimEmt3EventSourceGenerator.h
	DpsimEmt3GfmSourceGenerator.cpp
	DpsimEmt3GfmSourceGenerator.h
	DpsimEmt3GeneratorSourceGenerator.cpp
	DpsimEmt3GeneratorSourceGenerator.h
	DpsimEmt3LoadSourceGenerator.cpp
	DpsimEmt3LoadSourceGenerator.h
	DpsimEmt3InverterSourceGenerator.cpp
	DpsimEmt3InverterSourceGenerator.h
	DpsimEmt3PowerFlowSourceGenerator.cpp
	DpsimEmt3PowerFlowSourceGenerator.h
	DpsimEmt3RuntimeSourceGenerator.cpp
	DpsimEmt3RuntimeSourceGenerator.h
	DpsimEmt3SourceNameNormalizer.cpp
	DpsimEmt3SourceNameNormalizer.h
	DpsimEmt3SourceFormatting.h
	DpsimCanvasNetworkAdapter.cpp
	DpsimCanvasNetworkAdapter.h
	DpsimCanvasInProcessEmtAdapter.cpp
	DpsimCanvasInProcessEmtAdapter.h
	DpsimCanvasCaseSupport.h
	DpsimTopologyLayout.cpp
	DpsimTopologyLayout.h
	DpsimTopologyBackboneLayout.cpp
	DpsimTopologyBackboneLayout.h
	DpsimTopologyBusLayout.cpp
	DpsimTopologyBusLayout.h
	DpsimTopologySymbolGeometry.cpp
	DpsimTopologySymbolGeometry.h
	DpsimTopologyComponentPlacement.cpp
	DpsimTopologyComponentPlacement.h
	DpsimTopologyLayoutFinalizer.cpp
	DpsimTopologyLayoutFinalizer.h
	DpsimTopologyConnectionRouting.cpp
	DpsimTopologyConnectionRouting.h
	DpsimTopologyGridLayout.cpp
	DpsimTopologyGridLayout.h
	DpsimTopologyInputBuilder.cpp
	DpsimTopologyInputBuilder.h
	DpsimTopologyLayoutModel.h
	DpsimTopologyGraphvizLayout.cpp
	DpsimTopologyGraphvizLayout.h
	DpsimTopologyMeshedCoreLayout.cpp
	DpsimTopologyMeshedCoreLayout.h
	DpsimTopologyRouter.cpp
	DpsimTopologyRouter.h
	DpsimTopologySvgParser.cpp
	DpsimTopologySvgParser.h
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
		BenchmarkSwitchingVerifier.cpp
		BenchmarkSwitchingVerifier.h
		ComponentDropVerifier.cpp
		ComponentDropVerifier.h
		ComponentPortConnectionVerifier.cpp
		ComponentPortConnectionVerifier.h
		CppImportPathVerifier.cpp
		CppImportPathVerifier.h
		CppImportExportVerifier.cpp
		CppImportExportVerifier.h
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
		PlotWorkspaceVerifier.cpp
		PlotWorkspaceVerifier.h
		SequentialRunsVerifier.cpp
		SequentialRunsVerifier.h)
endif()
qt_add_qml_module(dpsim-gui
	URI DPsim.Gui
	VERSION 1.0
	QML_FILES
		Main.qml
		ApplicationWorkspace.qml
		ApplicationState.qml
		NetworkDocumentState.qml
		ApplicationControllerBindings.qml
		CaseLoadingOverlay.qml
		SimulationErrorDialog.qml
		ParameterBulkEditDialog.qml
		CppExportOptionsDialog.qml
		ApplicationTheme.qml
		ApplicationActions.qml
		ShortcutMenuItem.qml
		ProjectDialogs.qml
		ProjectDocumentActionState.qml
		ApplicationHeader.qml
		CanvasContextMenus.qml
		ComponentPalettePanel.qml
		NetworkCanvasView.qml
		NetworkCanvasRenderer.qml
		CanvasGrid.qml
		CanvasPanHandler.qml
		CanvasLargeNetworkInteraction.qml
		CanvasSourceOverlays.qml
		NetworkComponentDelegate.qml
		NetworkBusDelegate.qml
		LargeNetworkBusSymbolDelegate.qml
		LargeNetworkComponentSymbolDelegate.qml
		CanvasToolbar.qml
		CanvasEditingState.qml
		CanvasViewportState.qml
		CanvasGeometryState.qml
		CanvasSelectionState.qml
		NetworkRunEligibility.qml
		CanvasConnectionState.qml
		PropertiesEditor.qml
		EditableComponentProperties.qml
		EditableComponentParameter.qml
		EditableCaseProperties.qml
		EmtCanvasProperties.qml
		EmtCanvasSourceProperties.qml
		EmtSynchronousGeneratorProperties.qml
		EmtTransformerProperties.qml
		EmtBranchAndLoadProperties.qml
		EmtConverterProperties.qml
		EmtPassiveComponentProperties.qml
		PropertiesEditorState.qml
		NetworkLibraryWindow.qml
		ParameterTableWindow.qml
		ParameterTableRow.qml
		ParameterTableState.qml
		ParameterTableModel.js
		CanvasModel.js
		PlotWorkspaceWindow.qml
		PlotWorkspaceTile.qml
		PlotSignalPicker.qml
		PlotWorkspaceState.qml
		ProjectWorkspaceState.qml
		PlotResultState.qml
		LoggingSettingsPopup.qml
		SimulationSettingsPopup.qml
		ScheduledEventsPopup.qml
		ScheduledEventsState.qml
		ResultsDock.qml
		EngineeringUnits.js
		PlotRenderData.js
		SymbolImage.qml
		ResultPlot.qml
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

include(cmake/GuiPackaging.cmake)

if(DPSIM_GUI_ENABLE_QML_TESTS)
	include(cmake/GuiTests.cmake)
endif()
