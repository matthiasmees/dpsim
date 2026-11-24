configure_file(
	${CMAKE_CURRENT_SOURCE_DIR}/include/dpsim/Config.h.in
	${CMAKE_CURRENT_BINARY_DIR}/include/dpsim/Config.h
)

set(DPSIM_INCLUDE_DIRS
	${CMAKE_CURRENT_SOURCE_DIR}/include
	${CMAKE_CURRENT_BINARY_DIR}/include
)

add_subdirectory(src)

if(WITH_PYBIND)
	set(DPSIMPY_INCLUDE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}/include/dpsim/pybind)
	add_subdirectory(src/pybind)
endif()

if(DPSIM_BUILD_EXAMPLES)
	add_subdirectory(examples)
	else()
	file(GENERATE OUTPUT "${PROJECT_BINARY_DIR}/dpsim-cxx-examples-$<CONFIG>.json" CONTENT "[]\n")
endif()

file(GLOB_RECURSE HEADER_FILES include/*.h)

target_sources(dpsim PUBLIC
	FILE_SET public_headers
	TYPE HEADERS
	BASE_DIRS include
	FILES "${HEADER_FILES}"
)

target_sources(dpsim PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}/src/Visualization/SystemTopologyRenderer.cpp
)

install(TARGETS dpsim
	EXPORT dpsim
	FILE_SET public_headers DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
	INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
	RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
	ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
	LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)
