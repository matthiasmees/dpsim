# GUI focused/unit tests and behavior verifiers.
include_directories(${DPSIM_GUI_INCLUDE_DIRS})

if(DPSIM_GUI_ENABLE_QML_TESTS)
	add_executable(dpsim-gui-gfl-parameter-scaling-tests
		src/tests/GflParameterScalingTests.cpp
		include/dpsim-gui/parameters/GflParameterScaling.h)
	target_link_libraries(dpsim-gui-gfl-parameter-scaling-tests PRIVATE
			Qt6::Core Qt6::Test)
	target_compile_features(dpsim-gui-gfl-parameter-scaling-tests PRIVATE
		cxx_std_17)
	add_test(NAME dpsim-gui-gfl-parameter-scaling
			COMMAND $<TARGET_FILE:dpsim-gui-gfl-parameter-scaling-tests>)
	set_tests_properties(dpsim-gui-gfl-parameter-scaling PROPERTIES TIMEOUT 30)

	add_executable(dpsim-gui-gfm-parameter-scaling-tests
		src/tests/GfmParameterScalingTests.cpp
		include/dpsim-gui/parameters/GfmParameterScaling.h
		src/canvas/DpsimEmt3GfmSourceGenerator.cpp
		include/dpsim-gui/canvas/DpsimEmt3GfmSourceGenerator.h
		include/dpsim-gui/canvas/DpsimEmt3SourceFormatting.h)
	target_link_libraries(dpsim-gui-gfm-parameter-scaling-tests PRIVATE
			Qt6::Core Qt6::Test)
	target_compile_features(dpsim-gui-gfm-parameter-scaling-tests PRIVATE
			cxx_std_17)
	add_test(NAME dpsim-gui-gfm-parameter-scaling
			COMMAND $<TARGET_FILE:dpsim-gui-gfm-parameter-scaling-tests>)
	set_tests_properties(dpsim-gui-gfm-parameter-scaling PROPERTIES TIMEOUT 30)

	add_executable(dpsim-gui-cpp-example-catalog-tests
		src/tests/GuiCppExampleCatalogTests.cpp
		src/cpp-import/GuiCppExampleCatalog.cpp
		include/dpsim-gui/cpp-import/GuiCppExampleCatalog.h)
	target_link_libraries(dpsim-gui-cpp-example-catalog-tests PRIVATE
		Qt6::Core Qt6::Test)
	target_compile_features(dpsim-gui-cpp-example-catalog-tests PRIVATE
		cxx_std_17)
	add_test(NAME dpsim-gui-cpp-example-catalog
		COMMAND $<TARGET_FILE:dpsim-gui-cpp-example-catalog-tests>)
	set_tests_properties(dpsim-gui-cpp-example-catalog PROPERTIES TIMEOUT 30)

	add_executable(dpsim-gui-cpp-example-import-tests
		src/tests/GuiCppExampleImportTests.cpp
		src/cpp-import/GuiCppExampleImport.cpp
		src/cpp-import/DpsimCppExampleIntegration.cpp
		src/app/GuiPaths.cpp
		include/dpsim-gui/app/GuiPaths.h)
	target_link_libraries(dpsim-gui-cpp-example-import-tests PRIVATE
		Qt6::Core Qt6::Test)
	target_compile_features(dpsim-gui-cpp-example-import-tests PRIVATE
		cxx_std_17)
	target_compile_definitions(dpsim-gui-cpp-example-import-tests PRIVATE
		DPSIM_GUI_BUILD_DIR="${PROJECT_BINARY_DIR}"
		DPSIM_GUI_DATA_DIR="${PROJECT_SOURCE_DIR}/gui/data"
		DPSIM_GUI_INSTALL_DATADIR_FROM_BINDIR="${DPSIM_GUI_INSTALL_DATADIR_FROM_BINDIR}"
		DPSIM_GUI_INSTALL_PREFIX_FROM_BINDIR="${DPSIM_GUI_INSTALL_PREFIX_FROM_BINDIR}"
		DPSIM_GUI_SYMBOL_DIR="${PROJECT_SOURCE_DIR}/dpsim-models/resources/Visuals")
	add_test(NAME dpsim-gui-cpp-example-import
		COMMAND $<TARGET_FILE:dpsim-gui-cpp-example-import-tests>)
	set_tests_properties(dpsim-gui-cpp-example-import PROPERTIES TIMEOUT 30)

	add_executable(dpsim-gui-network-library-store-tests
		src/tests/NetworkLibraryStoreTests.cpp
		src/projects/NetworkLibraryStore.cpp
		include/dpsim-gui/projects/NetworkLibraryStore.h
		src/cim/GuiCimDemoCatalog.cpp
		include/dpsim-gui/cim/GuiCimDemoCatalog.h
		src/app/GuiPaths.cpp
		include/dpsim-gui/app/GuiPaths.h)
	target_link_libraries(dpsim-gui-network-library-store-tests PRIVATE
		Qt6::Core)
	target_compile_features(dpsim-gui-network-library-store-tests
		PRIVATE cxx_std_17)
	target_compile_definitions(dpsim-gui-network-library-store-tests PRIVATE
		DPSIM_GUI_BUILD_DIR="${PROJECT_BINARY_DIR}"
		DPSIM_GUI_DATA_DIR="${PROJECT_SOURCE_DIR}/gui/data"
		DPSIM_GUI_INSTALL_DATADIR_FROM_BINDIR="../../../share/dpsim"
		DPSIM_GUI_INSTALL_PREFIX_FROM_BINDIR="../../../"
		DPSIM_GUI_SYMBOL_DIR="${PROJECT_SOURCE_DIR}/dpsim-models/resources/Visuals")
	add_test(NAME dpsim-gui-network-library-store
		COMMAND $<TARGET_FILE:dpsim-gui-network-library-store-tests>)
	set_tests_properties(dpsim-gui-network-library-store PROPERTIES TIMEOUT 30)
	add_executable(dpsim-gui-zip-archive-tests
		src/tests/GuiZipArchiveTests.cpp
		src/app/GuiZipArchive.cpp
		include/dpsim-gui/app/GuiZipArchive.h)
	target_link_libraries(dpsim-gui-zip-archive-tests PRIVATE
		Qt6::Core Qt6::Test ZLIB::ZLIB)
	target_compile_features(dpsim-gui-zip-archive-tests PRIVATE cxx_std_17)
	add_test(NAME dpsim-gui-zip-archive
		COMMAND $<TARGET_FILE:dpsim-gui-zip-archive-tests>)
	set_tests_properties(dpsim-gui-zip-archive PROPERTIES TIMEOUT 30)
	add_executable(dpsim-gui-project-document-tests
		src/tests/GuiProjectDocumentTests.cpp
		src/projects/GuiProjectDocument.cpp
		include/dpsim-gui/projects/GuiProjectDocument.h)
	target_link_libraries(dpsim-gui-project-document-tests PRIVATE Qt6::Core)
	target_compile_features(dpsim-gui-project-document-tests PRIVATE cxx_std_17)
	add_test(NAME dpsim-gui-project-document
		COMMAND $<TARGET_FILE:dpsim-gui-project-document-tests>)
	set_tests_properties(dpsim-gui-project-document PROPERTIES TIMEOUT 30)
	add_executable(dpsim-gui-paths-tests src/tests/GuiPathsTests.cpp src/app/GuiPaths.cpp include/dpsim-gui/app/GuiPaths.h)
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
	add_executable(dpsim-gui-layout-result-applier-tests
		src/tests/GuiLayoutResultApplierTests.cpp
		src/app/GuiLayoutResultApplier.cpp
		include/dpsim-gui/app/GuiLayoutResultApplier.h
		src/app/GuiLayoutOrientation.cpp
		include/dpsim-gui/app/GuiLayoutOrientation.h)
	target_link_libraries(dpsim-gui-layout-result-applier-tests PRIVATE
		Qt6::Core Qt6::Gui Qt6::Test)
	target_compile_features(dpsim-gui-layout-result-applier-tests PRIVATE
		cxx_std_17)
	add_test(NAME dpsim-gui-layout-result-applier
		COMMAND $<TARGET_FILE:dpsim-gui-layout-result-applier-tests>)
	set_tests_properties(dpsim-gui-layout-result-applier PROPERTIES TIMEOUT 30)
	add_executable(dpsim-gui-csv-export-tests
		src/tests/GuiCsvExportTests.cpp
		src/results/GuiCsvExport.cpp
		include/dpsim-gui/results/GuiCsvExport.h
		src/results/GuiSignalMetadata.cpp
		include/dpsim-gui/results/GuiSignalMetadata.h
		src/results/GuiResultCsvExport.cpp
		include/dpsim-gui/results/GuiResultCsvExport.h)
	target_link_libraries(dpsim-gui-csv-export-tests PRIVATE Qt6::Core Qt6::Test)
	target_compile_features(dpsim-gui-csv-export-tests PRIVATE cxx_std_17)
	add_test(NAME dpsim-gui-csv-export
		COMMAND $<TARGET_FILE:dpsim-gui-csv-export-tests>)
	set_tests_properties(dpsim-gui-csv-export PROPERTIES TIMEOUT 30)
	add_executable(dpsim-gui-process-output-capture-tests
		src/tests/GuiProcessOutputCaptureTests.cpp
		src/app/GuiProcessOutputCapture.cpp
		include/dpsim-gui/app/GuiProcessOutputCapture.h)
	target_link_libraries(dpsim-gui-process-output-capture-tests PRIVATE
		Qt6::Core Qt6::Test)
	target_compile_features(dpsim-gui-process-output-capture-tests PRIVATE
		cxx_std_17)
	add_test(NAME dpsim-gui-process-output-capture
		COMMAND $<TARGET_FILE:dpsim-gui-process-output-capture-tests>)
	set_tests_properties(dpsim-gui-process-output-capture PROPERTIES TIMEOUT 30)
	add_executable(dpsim-gui-process-control-tests
		src/tests/GuiProcessControlTests.cpp
		src/app/GuiProcessControl.cpp
		include/dpsim-gui/app/GuiProcessControl.h)
	target_link_libraries(dpsim-gui-process-control-tests PRIVATE
		Qt6::Core Qt6::Test)
	target_compile_features(dpsim-gui-process-control-tests PRIVATE cxx_std_17)
	add_test(NAME dpsim-gui-process-control
		COMMAND $<TARGET_FILE:dpsim-gui-process-control-tests>)
	set_tests_properties(dpsim-gui-process-control PROPERTIES TIMEOUT 30)
	add_executable(dpsim-gui-process-environment-tests
		src/tests/GuiProcessEnvironmentTests.cpp
		src/app/GuiProcessEnvironment.cpp
		include/dpsim-gui/app/GuiProcessEnvironment.h)
	target_link_libraries(dpsim-gui-process-environment-tests PRIVATE
		Qt6::Core Qt6::Test)
	target_compile_features(dpsim-gui-process-environment-tests PRIVATE cxx_std_17)
	add_test(NAME dpsim-gui-process-environment
		COMMAND $<TARGET_FILE:dpsim-gui-process-environment-tests>)
	set_tests_properties(dpsim-gui-process-environment PROPERTIES TIMEOUT 30)
	add_executable(dpsim-gui-time-series-csv-reader-tests
		src/tests/GuiTimeSeriesCsvReaderTests.cpp
		src/results/GuiTimeSeriesCsvReader.cpp
		include/dpsim-gui/results/GuiTimeSeriesCsvReader.h
		src/results/GuiSignalMetadata.cpp
		include/dpsim-gui/results/GuiSignalMetadata.h)
	target_link_libraries(dpsim-gui-time-series-csv-reader-tests PRIVATE
		Qt6::Core Qt6::Test)
	target_compile_features(dpsim-gui-time-series-csv-reader-tests PRIVATE
		cxx_std_17)
	add_test(NAME dpsim-gui-time-series-csv-reader
		COMMAND $<TARGET_FILE:dpsim-gui-time-series-csv-reader-tests>)
	set_tests_properties(dpsim-gui-time-series-csv-reader PROPERTIES TIMEOUT 30)
	add_executable(dpsim-gui-settings-store-tests
		src/tests/GuiSettingsStoreTests.cpp
		src/app/GuiSettingsStore.cpp
		include/dpsim-gui/app/GuiSettingsStore.h)
	target_link_libraries(dpsim-gui-settings-store-tests PRIVATE
		Qt6::Core Qt6::Test)
	target_compile_features(dpsim-gui-settings-store-tests PRIVATE cxx_std_17)
	add_test(NAME dpsim-gui-settings-store
		COMMAND $<TARGET_FILE:dpsim-gui-settings-store-tests>)
	set_tests_properties(dpsim-gui-settings-store PROPERTIES TIMEOUT 30)
	add_executable(dpsim-gui-network-source-adapter-tests
		src/tests/DpsimIeee9NetworkAdapterTests.cpp
		src/simulation/DpsimIeee9NetworkAdapter.cpp
		include/dpsim-gui/simulation/DpsimIeee9NetworkAdapter.h)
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
	recovery-snapshot
	simulation-error-details
		network-validator
		engineering-units
	ieee9-edits
		ieee9-dynamic-ssn-gate
		undo-redo
		sequential-runs
		single-instance
		output-retention
		ieee9-emt-controller
		emt-simulation-matrix
		dp-gfm-stability
		sp-ph1-ssn-runner
		dc-emt-ssn-runner
		dc-dp-ssn-runner
		large-network-interactions
		plot-workspace
		power-flow-roles
		symbol-assets
		theme-consistency
		ssn-rlc-pf
		cpp-import-export
	)
	foreach(verifier IN LISTS DPSIM_GUI_VERIFIERS)
		if(verifier STREQUAL "network-benchmarks" OR
			verifier STREQUAL "inverter-setpoint-events")
			# GFM integration is deferred separately; keep the core IEEE network
			# and GFL event regressions inside their regular test targets.
			add_test(NAME "dpsim-gui-${verifier}"
				COMMAND $<TARGET_FILE:dpsim-gui> "--verify-${verifier}" "--skip-gfm")
		else()
			add_test(NAME "dpsim-gui-${verifier}"
				COMMAND $<TARGET_FILE:dpsim-gui> "--verify-${verifier}")
		endif()
		set_tests_properties("dpsim-gui-${verifier}" PROPERTIES
			ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
			TIMEOUT 240)
	endforeach()
	if(DPSIM_BUILD_EXAMPLES)
		# Exercise the mixed AC/DC MMC example through the same metadata catalog,
		# argument binding, executable resolution, result import, and plotting
		# path used by the Network Library UI.
		add_test(NAME dpsim-gui-hvdc-mmc-example
			COMMAND $<TARGET_FILE:dpsim-gui> "--verify-hvdc-mmc-example")
		set_tests_properties(dpsim-gui-hvdc-mmc-example PROPERTIES
			ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
			TIMEOUT 240)
		if(TARGET EMT_SSN_MMC_Matlab_P2P_HotStart)
			# The hot-start executable contains the analytic DC network, coupled
			# AC/DC initialization, cable KCL, power-balance, and bounded-drift
			# assertions. Keep this 5,000-step validation in the regular test path.
			add_test(NAME dpsim-ssn-mmc-hvdc-hotstart
				COMMAND $<TARGET_FILE:EMT_SSN_MMC_Matlab_P2P_HotStart>
					20e-6 0.1 0.5 500)
			set_tests_properties(dpsim-ssn-mmc-hvdc-hotstart PROPERTIES
				TIMEOUT 120)
		endif()
		if(TARGET EMT_SSN_MMC_Matlab_P2P_Results)
			# Keep the supplied MATLAB-results MMC realization executable in the
			# regular validation path too. A short run checks its independently
			# initialized operating point and three-terminal EMT stamps without
			# running the long default 10 s demonstration.
			add_test(NAME dpsim-ssn-mmc-reference-results
				COMMAND $<TARGET_FILE:EMT_SSN_MMC_Matlab_P2P_Results>
					20e-6 0.01 0.5 500)
			set_tests_properties(dpsim-ssn-mmc-reference-results PROPERTIES
				TIMEOUT 120)
		endif()
	endif()

	# Keep the SSN model-level numerical checks visible in the same CTest suite
	# as the GUI runner checks. These are small standalone executables built with
	# the C++ examples and validate equations directly, independently of GUI
	# initialization and result mapping.
	set(DPSIM_SSN_MODEL_VALIDATORS
		DP_Ph3_SSN_SynchronGenerator4Order_JacobianCheck
		DP_MixedPhaseVariableSSNCheck
		DP_Ph3_SSN_MMC_Check
		EMT_Ph3_SSN_SynchronGenerator4Order_GovernorCheck
		DP_Ph3_SSN_SynchronGeneratorFullOrder_JacobianCheck
		EMT_Ph3_SSN_SynchronGeneratorFullOrder_JacobianCheck
		EMT_Ph3_SSN_GFM_JacobianCheck
		SP_Ph1_SSN_Primitives_Validation)
	foreach(validator IN LISTS DPSIM_SSN_MODEL_VALIDATORS)
		if(TARGET ${validator})
			add_test(NAME "dpsim-ssn-${validator}"
				COMMAND $<TARGET_FILE:${validator}>)
			set_tests_properties("dpsim-ssn-${validator}" PROPERTIES
				TIMEOUT 120)
		endif()
	endforeach()
	set_tests_properties(dpsim-gui-layout-zoom-stress PROPERTIES RUN_SERIAL TRUE)
	# The network benchmark includes repeated IEEE118 DP/EMT event runs; on
	# slower native runners these numerical regressions can exceed four minutes.
	set_tests_properties(dpsim-gui-network-benchmarks PROPERTIES TIMEOUT 480)
	if(DPSIM_BUILD_EXAMPLES)
		add_test(NAME dpsim-dp-dc-ssn-validation
			COMMAND $<TARGET_FILE:DP_DC_SSN_Validation>)
		add_test(NAME dpsim-emt-dc-ssn-validation
			COMMAND $<TARGET_FILE:EMT_DC_SSN_Validation>)
		set_tests_properties(
			dpsim-dp-dc-ssn-validation dpsim-emt-dc-ssn-validation
			PROPERTIES TIMEOUT 120)
	endif()
	if(DPSIM_BUILD_EXAMPLES)
		add_test(NAME dpsim-gui-cpp-import-path
			COMMAND $<TARGET_FILE:dpsim-gui> "--verify-cpp-import-path")
		set_tests_properties(dpsim-gui-cpp-import-path PROPERTIES
			ENVIRONMENT "QT_QPA_PLATFORM=offscreen;DPSIM_GUI_TEST_CPP_PATH=${CMAKE_SOURCE_DIR}/dpsim/examples/cxx/Imported/ieee9_roundtrip.cpp"
			TIMEOUT 120)
		add_test(NAME dpsim-gui-cpp-layout-plots
			COMMAND $<TARGET_FILE:dpsim-gui> "--verify-cxx-layout-plots"
				cpp-DP_Slack_PiLine_PQLoad_with_PF_Init)
		set_tests_properties(dpsim-gui-cpp-layout-plots PROPERTIES
			ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
			TIMEOUT 180)
	endif()
	add_test(NAME dpsim-gui-dp-ph3-ssn-smoke
		COMMAND $<TARGET_FILE:dpsim-gui> "--run-dp-ph3-ssn-smoke")
	set_tests_properties(dpsim-gui-dp-ph3-ssn-smoke PROPERTIES
		ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
		TIMEOUT 240)
	add_test(NAME dpsim-gui-canvas-pv-generator-smoke
		COMMAND $<TARGET_FILE:dpsim-gui> "--run-canvas-pv-generator-smoke")
	set_tests_properties(dpsim-gui-canvas-pv-generator-smoke PROPERTIES
		ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
		TIMEOUT 240)
	add_test(NAME dpsim-gui-induction-motor-trip-regression
		COMMAND $<TARGET_FILE:dpsim-gui> "--run-induction-motor-trip-regression")
	set_tests_properties(dpsim-gui-induction-motor-trip-regression PROPERTIES
		ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
		TIMEOUT 240)
	add_test(NAME dpsim-gui-emt3-ground-smoke
		COMMAND $<TARGET_FILE:dpsim-gui> "--run-emt3-ground-smoke")
	set_tests_properties(dpsim-gui-emt3-ground-smoke PROPERTIES
		ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
		TIMEOUT 300)
	add_test(NAME dpsim-gui-blank-emt3-transformer-smoke
		COMMAND $<TARGET_FILE:dpsim-gui> "--run-blank-emt3-transformer-smoke")
	set_tests_properties(dpsim-gui-blank-emt3-transformer-smoke PROPERTIES
		ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
		TIMEOUT 300)
	add_test(NAME dpsim-gui-blank-emt3-smoke
		COMMAND $<TARGET_FILE:dpsim-gui> "--run-blank-emt3-smoke")
	set_tests_properties(dpsim-gui-blank-emt3-smoke PROPERTIES
		ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
		TIMEOUT 300)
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
			if(case_number EQUAL 9)
				add_test(NAME "dpsim-gui-network-library-ieee9-${domain_lower}"
					COMMAND $<TARGET_FILE:dpsim-gui>
						"--verify-cim-library-run" "${domain}" "ieee9"
						"--check-pf-initialized-dynamic")
				set_tests_properties("dpsim-gui-network-library-ieee9-${domain_lower}"
					PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 300)
			endif()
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
