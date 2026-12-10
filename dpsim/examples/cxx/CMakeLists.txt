set(LIBRARIES "dpsim")

if(NOT WIN32)
	# Needed so CIMParser and Arabica (which are first compiled into static libs)
	# can be included in the .so
	set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fPIC")
endif()

# Targets
set(CIRCUIT_SOURCES
	# DP examples
	Circuits/DP_VS_RL1.cpp
	Circuits/DP_Circuits.cpp
	Circuits/DP_Basics_DP_Sims.cpp
	Circuits/DP_PiLine.cpp
	Circuits/DP_DecouplingLine.cpp
	Circuits/DP_Diakoptics.cpp
	Circuits/DP_Ph3_Diakoptics_MutualCoupling.cpp
	Circuits/EMT_DP_Ph3_CurrentSource_PF_Init.cpp
	Circuits/EMT_DP_Ph3_Passive_PF_Init.cpp
	Circuits/DP_Ph1_Shunt_PF_Init.cpp
	Circuits/DP_VSI.cpp

	# DP examples with PF initialization
	Circuits/DP_Slack_PiLine_PQLoad_with_PF_Init.cpp
	Circuits/DP_Slack_PiLine_VSI_with_PF_Init.cpp
	Circuits/DP_Slack_PiLine_VSI_Ramp_with_PF_Init.cpp

	# Powerflow examples
	Circuits/PF_Slack_PiLine_PQLoad.cpp

	# EMT examples
	Circuits/EMT_CS_RL1.cpp
	Circuits/EMT_VS_RL1.cpp
	Circuits/EMT_Circuits.cpp
	Circuits/DP_Basics_EMT_Sims.cpp
	#Circuits/EMT_ResVS_RL_Switch.cpp
	Circuits/EMT_VSI.cpp
	Circuits/EMT_PiLine.cpp
	Circuits/EMT_DecouplingLine_Ph3.cpp
	Circuits/EMT_Diakoptics.cpp
	Circuits/EMT_Ph3_R3C1L1CS1_RC_vs_SSN.cpp
	Circuits/EMT_Ph3_RLC1VS1_RC_vs_SSN.cpp
	Circuits/EMT_Ph1_General2TerminalSSN.cpp
	Circuits/EMT_RC_split_decoupled_node_DC.cpp
	Circuits/EMT_RC_split_decoupled_node.cpp
	Circuits/EMT_RC_split_decoupled_node_Ph3.cpp
	Circuits/DP_Ph1_SSN_Full_Serial_RLC.cpp
	Circuits/DP_Ph1_General2TerminalSSN.cpp
	Circuits/DP_Ph3_R3C1L1CS1.cpp
	Circuits/DP_Ph3_RLC1VS1_RC_vs_SSN.cpp
	Circuits/DP_Ph3_R3C1L1CS1_RC_vs_SSN.cpp
	Circuits/DP_Ph3_R3C1L1CS1_RC_vs_SSN_Fault.cpp
	Circuits/DP_Ph3_Switch_vs_SeriesSwitch.cpp
	Circuits/EMT_Ph3_R3C1L1CS1_RC_vs_SSN_Fault.cpp
	Circuits/DP_Ph3_SSN_Grid_Validation.cpp
	Circuits/EMT_Ph3_SSN_Grid_Validation.cpp

	# EMT examples with PF initialization
	Circuits/EMT_Slack_PiLine_PQLoad_with_PF_Init.cpp
	Circuits/EMT_Slack_PiLine_VSI_with_PF_Init.cpp
	Circuits/EMT_Slack_PiLine_VSI_Ramp_with_PF_Init.cpp
	Circuits/EMT_Ph3_PQLoad.cpp

	# SP examples
	Circuits/SP_Circuits.cpp
	Circuits/SP_PiLine.cpp
	Circuits/SP_ITM_withPiLine_Ph1.cpp
	Circuits/SP_Slack_PiLine_VSI_with_PF_Init.cpp
	Circuits/SP_Slack_PiLine_VSI_Ramp_with_PF_Init.cpp
	Circuits/SP_Slack_PiLine_PQLoad_with_PF_Init.cpp
	Circuits/SP_RC_split_decoupled_node.cpp
	Circuits/SP_Ph1_General2TerminalSSN.cpp

	# Combined EMT/DP/SP examples
	Circuits/EMT_DP_SP_Slack.cpp
	Circuits/EMT_DP_SP_VS_Init.cpp
	Circuits/EMT_DP_SP_VS_RLC.cpp
	Circuits/DP_EMT_RL_SourceStep.cpp
	Circuits/EMT_DP_SP_Trafo.cpp
	Circuits/EMT_DP_SP_Slack_PiLine_PQLoad_FrequencyRamp_CosineFM.cpp

	# Transformer no-load and short-circuit tests
	Circuits/DP_Ph1_Transformer_OpenShortCircuit.cpp
	Circuits/DP_Ph1_Transformer_OpenSecondaryStepSweep.cpp

	# IEEE 9-bus, 4th-order synchronous generators (PF-initialized)
	Circuits/SP_Ph1_IEEE9_4Order.cpp
	Circuits/DP_Ph1_IEEE9_4Order.cpp
	Circuits/EMT_Ph3_IEEE9_4Order.cpp
	Circuits/EMT_Ph3_IEEE9_SSN_InverterMix.cpp

	#SMIB
	Circuits/SP_SynGenTrStab_SMIB_SteadyState.cpp
	Circuits/DP_SynGenTrStab_SMIB_SteadyState.cpp
	Circuits/EMT_SynGenTrStab_SMIB_SteadyState.cpp
	Circuits/SP_SynGenTrStab_SMIB_Fault.cpp
	Circuits/DP_SynGenTrStab_SMIB_Fault.cpp
	Circuits/EMT_SynGenDQ7odTrapez_SMIB_Fault.cpp
	Circuits/EMT_SynGenDQ7odTrapez_OperationalParams_SMIB_Fault.cpp
	Circuits/EMT_SynGenDQ7odTrapez_DP_SynGenTrStab_SMIB_Fault.cpp
	Circuits/EMT_SynGenTrStab_SMIB_Fault.cpp
	Circuits/SP_SynGenTrStab_SMIB_Fault_KundurExample1.cpp
	Circuits/EMT_SynGenVBR_OperationalParams_SMIB_Fault.cpp
	Circuits/EMT_SynGenVBR_SMIB_Fault.cpp
	Circuits/SP_ReducedOrderSG_SMIB_Fault.cpp
	Circuits/DP_ReducedOrderSG_SMIB_Fault.cpp
	Circuits/EMT_ReducedOrderSG_SMIB_Fault.cpp
	Circuits/SP_ReducedOrderSG_VBR_Load_Fault.cpp
	Circuits/DP_ReducedOrderSG_VBR_Load_Fault.cpp
	Circuits/EMT_ReducedOrderSG_VBR_Load_Fault.cpp
	Circuits/EMT_SynGen4OrderIter_SMIB_Fault.cpp

	# SMIB Reduced Order - Load step
	Circuits/SP_SMIB_ReducedOrderSG_LoadStep.cpp
	Circuits/DP_SMIB_ReducedOrderSG_LoadStep.cpp
	Circuits/EMT_SMIB_ReducedOrderSG_LoadStep.cpp
	Circuits/EMT_SMIB_ReducedOrderSGIterative_LoadStep.cpp
	Circuits/DP_SMIB_ReducedOrderSGIterative_LoadStep.cpp

	# 3Bus System
	Circuits/SP_SynGenTrStab_3Bus_SteadyState.cpp
	Circuits/DP_SynGenTrStab_3Bus_SteadyState.cpp
	Circuits/DP_SynGenTrStab_3Bus_Fault.cpp
	Circuits/SP_SynGenTrStab_3Bus_Fault.cpp

	# DC
	Circuits/EMT_DC_PiLine_SourceStep.cpp
	Circuits/EMT_DC_SSN_Validation.cpp
)

if(WITH_JSON)
	list(APPEND CIRCUIT_SOURCES
		Circuits/EMT_SynGenDQ7odTrapez_OperationalParams_SMIB_Fault_JsonSyngenParams.cpp
	)
endif()

set(SYNCGEN_SOURCES
	Components/DP_SynGenDq7odTrapez_SteadyState.cpp
	Components/DP_SynGenDq7odTrapez_ThreePhFault.cpp
	Components/DP_SynGenTrStab_SteadyState.cpp
	Components/DP_SynGenTrStab_LoadStep.cpp
	Components/DP_EMT_SynGenDq7odTrapez_SteadyState.cpp
	Components/DP_EMT_SynGenDq7odTrapez_ThreePhFault.cpp
	Components/DP_EMT_SynGenDq7odTrapez_LoadStep.cpp
	Components/DP_SP_SynGenTrStab_testModels.cpp
	Components/DP_SP_SynGenTrStab_testModels_doubleLine.cpp
	Components/EMT_SynchronGenerator9OrderDCIM_LoadStep_TurbineGovernor_Exciter.cpp
	Components/EMT_SynchronGenerator9OrderVBR_LoadStep_TurbineGovernor_Exciter.cpp
	Components/EMT_DP_Switch_3Mode_Benchmark.cpp
)

set(INVERTER_SOURCES
	Components/DP_Inverter_Grid.cpp
	Components/DP_Inverter_Grid_Parallel_FreqSplit.cpp
	Components/DP_Inverter_Grid_Sequential_FreqSplit.cpp
	Components/EMT_Ph3_GFM_Test.cpp
)

set(SSN_SOURCES
Components/EMT_Ph3_GenericTwoTerminalVTypeSSN.cpp
Components/EMT_Ph3_PiecewiseLinearInductor.cpp
Components/EMT_Ph3_AvVoltSourceInverterStateSpace.cpp
Components/EMT_Ph3_2T_I_Type_SSN.cpp
Components/DP_Ph1_MixedVariableSSN_vs_FixedSSN.cpp
Components/DP_Ph1_AvVoltSourceInverterStateSpace.cpp
Components/DP_Ph3_AvVoltSourceInverterStateSpace.cpp
Components/DP_Ph3_SSN_SynchronGenerator4Order_JacobianCheck.cpp
Components/DP_MixedPhaseVariableSSNCheck.cpp
Components/DP_Ph3_SSN_MMC_Check.cpp
Components/EMT_Ph3_SSN_SynchronGenerator4Order_GovernorCheck.cpp
Components/DP_Ph3_SSN_SynchronGeneratorFullOrder_JacobianCheck.cpp
Components/EMT_Ph3_SSN_SynchronGeneratorFullOrder_JacobianCheck.cpp
Components/DP_DC_SSN_Validation.cpp
Components/SP_Ph1_SSN_Primitives_Validation.cpp
Components/EMT_SSN_GFM_Test.cpp
Components/EMT_SSN_MMC_Matlab_P2P_HotStart.cpp
Components/EMT_SSN_MMC_Matlab_P2P_Results.cpp
Components/EMT_Ph3_SSN_GFM_JacobianCheck.cpp
Components/EMT_Ph3_GFL_Comparison.cpp
Components/EMT_Ph3_SSN_InductionMotor_LoadSwitch.cpp
)

set(STATE_SPACE_SOURCES
StateSpace/EMT_Ph3_RLC_StateSpaceExtraction.cpp
StateSpace/EMT_Ph3_Composite_StateSpaceExtraction.cpp
StateSpace/EMT_Ph3_Switch_StateSpaceExtraction.cpp
StateSpace/EMT_Ph3_GFL_Split_StateSpaceExtraction.cpp
StateSpace/DP_Ph1_RLC_StateSpaceExtraction.cpp
StateSpace/DP_Ph1_Inverter_StateSpaceExtraction.cpp
StateSpace/DP_Ph1_Composite_StateSpaceExtraction.cpp
StateSpace/DP_Ph1_Switch_StateSpaceExtraction.cpp
)

# Targets required for tests in the Jupyter Notebooks. This list is only for grouping the (already configured) targets, so every entry
# also has to appear in another list in this file.
list(APPEND TEST_SOURCES
	Circuits/DP_Ph3_SSN_Grid_Validation.cpp
	Circuits/EMT_Ph3_SSN_Grid_Validation.cpp
	Circuits/SP_Ph1_IEEE9_4Order.cpp
	Circuits/DP_Ph1_IEEE9_4Order.cpp
	Circuits/EMT_Ph3_IEEE9_4Order.cpp
	Circuits/EMT_Ph3_IEEE9_SSN_InverterMix.cpp
	Circuits/SP_ReducedOrderSG_SMIB_Fault.cpp
	Circuits/SP_ReducedOrderSG_VBR_Load_Fault.cpp
	Circuits/DP_ReducedOrderSG_VBR_Load_Fault.cpp
	Circuits/EMT_ReducedOrderSG_VBR_Load_Fault.cpp
	Circuits/SP_SynGenTrStab_SMIB_Fault_KundurExample1.cpp
	Circuits/EMT_SynGenDQ7odTrapez_OperationalParams_SMIB_Fault.cpp
	Components/EMT_SynchronGenerator9OrderDCIM_LoadStep_TurbineGovernor_Exciter.cpp
	Components/EMT_SynchronGenerator9OrderVBR_LoadStep_TurbineGovernor_Exciter.cpp
	Circuits/DP_Slack_PiLine_VSI_Ramp_with_PF_Init.cpp
	Circuits/EMT_SynGenVBR_OperationalParams_SMIB_Fault.cpp
	Circuits/EMT_SynGenVBR_SMIB_Fault.cpp
	Circuits/EMT_SynGenDQ7odTrapez_SMIB_Fault.cpp
	Circuits/EMT_Slack_PiLine_VSI_Ramp_with_PF_Init.cpp
	Circuits/SP_Slack_PiLine_VSI_Ramp_with_PF_Init.cpp
	Circuits/EMT_DP_SP_Slack_PiLine_PQLoad_FrequencyRamp_CosineFM.cpp
	Circuits/DP_SMIB_ReducedOrderSG_LoadStep.cpp
	Circuits/DP_SMIB_ReducedOrderSGIterative_LoadStep.cpp
	Circuits/EMT_Ph3_R3C1L1CS1_RC_vs_SSN.cpp
	Circuits/EMT_Ph3_RLC1VS1_RC_vs_SSN.cpp
	Circuits/EMT_Ph1_General2TerminalSSN.cpp
	Circuits/SP_Ph1_General2TerminalSSN.cpp
	Components/EMT_Ph3_SSN_InductionMotor_LoadSwitch.cpp
	# Short, numerically checked EMT AC/DC MMC point-to-point run.
	Components/EMT_SSN_MMC_Matlab_P2P_HotStart.cpp
)

if(WITH_SUNDIALS)
	list(APPEND SYNCGEN_SOURCES
		Components/DP_SynGenDq7odODE_SteadyState.cpp
		Components/DP_SynGenDq7odODE_ThreePhFault.cpp
		Components/DP_Multimachine_DQ_Parallel.cpp
		Components/DP_EMT_SynGenDq7odODE_SteadyState.cpp
		Components/DP_EMT_SynGenDq7odODE_ThreePhFault.cpp
		Components/DP_EMT_SynGenDq7odODE_LoadStep.cpp
	)

	set(DAE_SOURCES
		DAE/DAE_DP_test.cpp
	)
endif()

if(WITH_RT)
	set(RT_SOURCES
		RealTime/RT_DP_CS_R1.cpp
		RealTime/RT_DP_VS_RL2.cpp
	)
endif()

if(WITH_CIM)
	list(APPEND LIBRARIES CIMPP::cimpp)

	set(CIM_SOURCES
		CIM/WSCC-9bus_CIM.cpp
		CIM/WSCC-9bus_CIM_Dyn.cpp
		CIM/WSCC-9bus_CIM_Dyn_Switch.cpp
		CIM/SP_WSCC-9bus_CIM_Dyn_Switch.cpp
		CIM/EMT_WSCC-9bus_IdealVS.cpp
		CIM/EMT_WSCC-9bus_IdealCS.cpp
		CIM/EMT_WSCC-9bus_FullOrderSG.cpp
		CIM/EMT_WSCC-9bus_VBR.cpp
		CIM/DP_WSCC-9bus_IdealVS.cpp

		# WSCC Reduced Order
		CIM/SP_WSCC9bus_SGReducedOrderVBR.cpp
		CIM/EMT_WSCC9bus_SGReducedOrderVBR.cpp
		CIM/DP_WSCC9bus_SGReducedOrderVBR.cpp
		CIM/DP_WSCC9bus_SGReducedOrderIter.cpp

		# PF(Power Flow) example
		CIM/Slack_Trafo_Load.cpp
		CIM/Slack_TrafoTapChanger_Load.cpp
		CIM/CIGRE_MV_PowerFlowTest.cpp
		CIM/CIGRE_MV_PowerFlowTest_LoadProfiles.cpp
		CIM/IEEE_LV_PowerFlowTest.cpp

		# WSCC examples
		CIM/WSCC_9bus_mult_decoupled.cpp
		CIM/WSCC_9bus_mult_coupled.cpp
		CIM/WSCC_9bus_mult_diakoptics.cpp
		CIM/DP_WSCC_9bus_split_decoupled.cpp
		CIM/EMT_WSCC_9bus_split_decoupled.cpp
		CIM/EMT_WSCC_9bus_split_decoupled_node.cpp
		CIM/EMT_WSCC_9bus_split_decoupledHalfComp.cpp

		# CIGRE MV examples
		CIM/PF_CIGRE_MV_withDG.cpp
		CIM/DP_CIGRE_MV_withoutDG.cpp
		CIM/DP_CIGRE_MV_withDG.cpp
		CIM/DP_CIGRE_MV_withDG_withLoadStep.cpp
		CIM/EMT_CIGRE_MV_withoutDG.cpp
		CIM/EMT_CIGRE_MV_withDG.cpp
		CIM/EMT_CIGRE_MV_withDG_withLoadStep.cpp

		# IEEE 39 examples
		CIM/EMT_IEEE_39bus_CIM.cpp
		CIM/EMT_IEEE_39bus_Multi_CIM.cpp
	)

	list(APPEND TEST_SOURCES
		CIM/DP_WSCC-9bus_IdealVS.cpp
		CIM/EMT_WSCC-9bus_IdealCS.cpp
		CIM/EMT_WSCC-9bus_IdealVS.cpp
		CIM/SP_WSCC9bus_SGReducedOrderVBR.cpp
		CIM/EMT_IEEE_39bus_Multi_CIM.cpp
	)

	if(WITH_RT)
		list(APPEND RT_SOURCES
			# The Loadflow example needs CIM++ and RT
			RealTime/RT_CIGRE_MV_PowerFlowTest.cpp
		)
	endif()
endif()

if(WITH_OPENMP)
	list(APPEND LIBRARIES OpenMP::OpenMP_CXX)
endif()

add_custom_target(tests)

foreach(SOURCE
		${CIRCUIT_SOURCES}
		${SYNCGEN_SOURCES}
		${VARFREQ_SOURCES}
		${RT_SOURCES}
		${CIM_SOURCES}
		${CIM_SOURCES_POSIX}
		${DAE_SOURCES}
		${INVERTER_SOURCES}
		${SSN_SOURCES}
		${STATE_SPACE_SOURCES})
	get_filename_component(TARGET ${SOURCE} NAME_WE)

	add_executable(${TARGET} ${SOURCE})
	set_property(TARGET ${TARGET} PROPERTY DPSIM_GUI_SOURCE "${SOURCE}")
	list(APPEND DPSIM_GUI_CXX_TARGETS ${TARGET})

	target_link_libraries(${TARGET} ${LIBRARIES})
	target_include_directories(${TARGET} PRIVATE ${INCLUDE_DIRS})
	target_compile_options(${TARGET} PUBLIC ${DPSIM_CXX_FLAGS})
endforeach()

# Imported C++ examples are appended before the GUI catalog and install rules
# are generated, so the GUI can reopen and run a just-exported source file.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/Imported/CMakeLists.txt")
	add_subdirectory(Imported)
endif()

if(APPLE AND DPSIM_BUILD_GUI AND DPSIM_GUI_BUNDLE_SHARED_DPSIM)
	set_target_properties(${DPSIM_GUI_CXX_TARGETS} PROPERTIES
		INSTALL_RPATH "@executable_path/../../Frameworks")
endif()

# Keep the GUI's example picker aligned with the actual C++ executable
# targets. The GUI consumes this manifest and uses the common process runner;
# individual examples do not need GUI-specific wrapper classes.
set(DPSIM_GUI_CXX_MANIFEST "[\n")
set(DPSIM_GUI_CXX_FIRST TRUE)
foreach(TARGET IN LISTS DPSIM_GUI_CXX_TARGETS)
	get_target_property(SOURCE ${TARGET} DPSIM_GUI_SOURCE)
	file(READ "${CMAKE_CURRENT_SOURCE_DIR}/${SOURCE}" SOURCE_CONTENT)
	set(HAS_SYSTEM_TOPOLOGY false)
	if(SOURCE_CONTENT MATCHES "(\\.|->)[ \t\r\n]*setSystem[ \t\r\n]*[(]")
		set(HAS_SYSTEM_TOPOLOGY true)
	endif()
	if(DPSIM_GUI_CXX_FIRST)
		set(DPSIM_GUI_CXX_FIRST FALSE)
	else()
		string(APPEND DPSIM_GUI_CXX_MANIFEST ",\n")
	endif()
	string(APPEND DPSIM_GUI_CXX_MANIFEST
		"  {\"id\": \"cpp-${TARGET}\", \"name\": \"${TARGET}\", \"target\": \"${TARGET}\", \"source\": \"dpsim/examples/cxx/${SOURCE}\", \"hasSystemTopology\": ${HAS_SYSTEM_TOPOLOGY}, \"executable\": \"$<TARGET_FILE:${TARGET}>\", \"installedExecutable\": \"${CMAKE_INSTALL_LIBEXECDIR}/dpsim/examples/$<TARGET_FILE_NAME:${TARGET}>\"}")
endforeach()
string(APPEND DPSIM_GUI_CXX_MANIFEST "\n]\n")
file(GENERATE OUTPUT "${PROJECT_BINARY_DIR}/dpsim-cxx-examples-$<CONFIG>.json"
	CONTENT "${DPSIM_GUI_CXX_MANIFEST}")

if(DPSIM_BUILD_GUI)
	if(APPLE)
		# Keep standalone C++ examples inside the app bundle only when requested.
		# Otherwise, the installed app can use the examples from its local build
		# tree while keeping the bundle focused on the GUI runtime and case data.
		set(DPSIM_GUI_CXX_EXAMPLES_DESTINATION
			dpsim-gui.app/Contents/Helpers/cxx-examples)
		set(DPSIM_GUI_CXX_MANIFEST_DESTINATION
			dpsim-gui.app/Contents/Resources)
		if(DPSIM_GUI_BUNDLE_CXX_EXAMPLES)
			install(TARGETS ${DPSIM_GUI_CXX_TARGETS}
				RUNTIME DESTINATION ${DPSIM_GUI_CXX_EXAMPLES_DESTINATION}
				COMPONENT DPsimGUI)
		endif()
		install(FILES "${PROJECT_BINARY_DIR}/dpsim-cxx-examples-$<CONFIG>.json"
			DESTINATION ${DPSIM_GUI_CXX_MANIFEST_DESTINATION}
			RENAME dpsim-cxx-examples.json
			COMPONENT DPsimGUI)
		add_custom_target(dpsim-cxx-examples DEPENDS ${DPSIM_GUI_CXX_TARGETS})
	else()
		install(TARGETS ${DPSIM_GUI_CXX_TARGETS}
			RUNTIME DESTINATION ${CMAKE_INSTALL_LIBEXECDIR}/dpsim/examples
			COMPONENT DPsimGUI)
		install(FILES "${PROJECT_BINARY_DIR}/dpsim-cxx-examples-$<CONFIG>.json"
			DESTINATION ${CMAKE_INSTALL_DATADIR}/dpsim
			RENAME dpsim-cxx-examples.json
			COMPONENT DPsimGUI)
	endif()
	if(NOT APPLE OR DPSIM_GUI_BUNDLE_CXX_EXAMPLES)
		foreach(TARGET IN LISTS DPSIM_GUI_CXX_TARGETS)
			get_target_property(SOURCE ${TARGET} DPSIM_GUI_SOURCE)
			get_filename_component(SOURCE_DIRECTORY "${SOURCE}" DIRECTORY)
			if(APPLE)
				install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/${SOURCE}"
					DESTINATION "dpsim-gui.app/Contents/Resources/dpsim/cxx/${SOURCE_DIRECTORY}"
					COMPONENT DPsimGUI)
			else()
				install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/${SOURCE}"
					DESTINATION "${CMAKE_INSTALL_DATADIR}/dpsim/cxx/${SOURCE_DIRECTORY}"
					COMPONENT DPsimGUI)
			endif()
		endforeach()
	endif()
endif()

foreach(TEST_SOURCE ${TEST_SOURCES})
	get_filename_component(TARGET ${TEST_SOURCE} NAME_WE)
	add_dependencies(tests ${TARGET})
endforeach()

# A focused mixed AC/DC SSN regression: the example checks its initialized
# cable-current/KCL/power balance and enforces bounded DC-link drift during a
# short EMT run. Keep this explicit target light instead of building/running the
# entire examples suite for MMC validation.
if(TARGET EMT_SSN_MMC_Matlab_P2P_HotStart)
	add_custom_target(validate_ssn_mmc_hvdc
		COMMAND $<TARGET_FILE:EMT_SSN_MMC_Matlab_P2P_HotStart> 20e-6 0.1 0.5 500
		DEPENDS EMT_SSN_MMC_Matlab_P2P_HotStart
		USES_TERMINAL
		COMMENT "Validating the SSN MMC AC/DC EMT point-to-point example"
	)
endif()

add_subdirectory(cim_graphviz)
add_subdirectory(signals)
