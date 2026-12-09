# Platform-specific deployment and shared GUI install rules.
# Included from gui/CMakeLists.txt after dpsim-gui is defined.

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
					get_filename_component(library_directory
						"${library}" DIRECTORY)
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
	# Install the scalable app icon under the desktop entry's icon name so
	# Linux docks and app menus can render it at their native scale.
	install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/assets/dpsim_app_icon_light.svg
		DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/icons/hicolor/scalable/apps
		RENAME dpsim.svg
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
