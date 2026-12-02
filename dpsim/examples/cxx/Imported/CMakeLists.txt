# C++ examples exported from DPsim Power System Studio.
# DPsim GUI imported target: Imported_ieee9_roundtrip
add_executable(Imported_ieee9_roundtrip "ieee9_roundtrip.cpp")
target_link_libraries(Imported_ieee9_roundtrip PRIVATE dpsim)
target_include_directories(Imported_ieee9_roundtrip PRIVATE ${DPSIM_INCLUDE_DIRS})
target_compile_options(Imported_ieee9_roundtrip PRIVATE ${DPSIM_CXX_FLAGS})
set_property(TARGET Imported_ieee9_roundtrip PROPERTY DPSIM_GUI_SOURCE "Imported/ieee9_roundtrip.cpp")
list(APPEND DPSIM_GUI_CXX_TARGETS Imported_ieee9_roundtrip)
set(DPSIM_GUI_CXX_TARGETS ${DPSIM_GUI_CXX_TARGETS} PARENT_SCOPE)
