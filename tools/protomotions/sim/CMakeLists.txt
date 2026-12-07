# The humanoids of the library as a shared library for a trainer, see nebenan_sim.c and ../README.md. Off by default,
# because a shared library needs the library and Box3D built as position independent code:
#   cmake -S . -B build-sim -DNEBENAN_PROTOMOTIONS_SIM=ON -DNEBENAN_TESTS=OFF -DNEBENAN_BENCHMARK=OFF -DNEBENAN_DEMO=OFF
#   cmake --build build-sim --config Release --target nebenan_sim nebenan_sim_check
add_library(nebenan_sim SHARED nebenan_sim.c nebenan_sim.h)
target_link_libraries(nebenan_sim PRIVATE nebenan::nebenan)
set_target_properties(nebenan_sim PROPERTIES
	C_STANDARD 17
	C_STANDARD_REQUIRED YES
	C_EXTENSIONS YES
	C_VISIBILITY_PRESET hidden
)

add_executable(nebenan_sim_check sim_check.c)
target_link_libraries(nebenan_sim_check PRIVATE nebenan_sim)
set_target_properties(nebenan_sim_check PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS YES)

foreach(target nebenan_sim nebenan_sim_check)
	if(MSVC)
		target_compile_options(${target} PRIVATE /W4 /wd4201)
	else()
		target_compile_options(${target} PRIVATE -Wall -Wextra)
	endif()
endforeach()
if(UNIX AND NOT APPLE)
	target_link_libraries(nebenan_sim_check PRIVATE m)
endif()
