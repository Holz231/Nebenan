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
if(MINGW)
	# The runtime of MinGW in the DLL, so that it needs only DLLs of Windows: Python has not looked on PATH for the DLLs
	# a DLL needs since 3.8, so ctypes could not load one that needs libgcc_s_seh-1.dll and, without -static,
	# libwinpthread-1.dll from the folder of MinGW, found 16 December 2026
	target_link_options(nebenan_sim PRIVATE -static)
endif()

add_executable(nebenan_sim_check sim_check.c)
target_link_libraries(nebenan_sim_check PRIVATE nebenan_sim)
set_target_properties(nebenan_sim_check PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS YES)

# A figure of the library that tracks a motion with a trained network, F99: with the files of export_tracker.py
#   nebenan_track_check tracker.bin motion.bin [seconds]
add_executable(nebenan_track_check track_check.c)
target_link_libraries(nebenan_track_check PRIVATE nebenan::nebenan)
set_target_properties(nebenan_track_check PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS YES)

# The gait of a steered humanoid of the library recorded as motions for nebenan_track_check
#   nebenan_gait_check DIR
add_executable(nebenan_gait_check gait_check.c)
target_link_libraries(nebenan_gait_check PRIVATE nebenan::nebenan)
set_target_properties(nebenan_gait_check PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS YES)

# Banks of recorded motions as the library loads them, F101: with the files of export_bank.py
#   nebenan_bank_check file.nbbank ...
add_executable(nebenan_bank_check bank_check.c)
target_link_libraries(nebenan_bank_check PRIVATE nebenan::nebenan)
set_target_properties(nebenan_bank_check PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS YES)

# A steered humanoid that walks after a bank of motions against one with the gait of the library, F101 round 257
#   nebenan_match_check [--bank FILE] program | random COUNT SECONDS [SEED] | cost FIGURES SECONDS [SEED [THREADS]]
#   nebenan_limit_check file.nbbank ...
add_executable(nebenan_limit_check limit_check.c)
target_link_libraries(nebenan_limit_check PRIVATE nebenan::nebenan)
set_target_properties(nebenan_limit_check PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS YES)

# The wrists of the banks with the turn of the forearm before the bend of the hand, as in a human arm:
#   nebenan_hand_check file.nbbank ...
add_executable(nebenan_hand_check hand_check.c)
target_link_libraries(nebenan_hand_check PRIVATE nebenan::nebenan)
set_target_properties(nebenan_hand_check PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS YES)

# How deep the bones of the banks lie in each other, and the arms turned out of the body, see nbHumanoidArmsOut:
#   nebenan_arms_check [--out DIR] file.nbbank ...
add_executable(nebenan_arms_check arms_check.c)
target_link_libraries(nebenan_arms_check PRIVATE nebenan::nebenan)
set_target_properties(nebenan_arms_check PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS YES)

add_executable(nebenan_match_check match_check.c)
target_link_libraries(nebenan_match_check PRIVATE nebenan::nebenan)
set_target_properties(nebenan_match_check PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS YES)

foreach(target nebenan_sim nebenan_sim_check nebenan_track_check nebenan_gait_check nebenan_bank_check nebenan_match_check nebenan_limit_check nebenan_hand_check nebenan_arms_check)
	# The sums of floats as they are written, as in the library: no a * b + c in one rounding, where a processor has it
	if(MSVC)
		target_compile_options(${target} PRIVATE /W4 /wd4201 /fp:precise)
	else()
		target_compile_options(${target} PRIVATE -Wall -Wextra -ffp-contract=off)
	endif()
endforeach()
if(UNIX AND NOT APPLE)
	target_link_libraries(nebenan_sim_check PRIVATE m)
	target_link_libraries(nebenan_track_check PRIVATE m)
	target_link_libraries(nebenan_gait_check PRIVATE m)
	target_link_libraries(nebenan_bank_check PRIVATE m)
	target_link_libraries(nebenan_match_check PRIVATE m)
endif()
