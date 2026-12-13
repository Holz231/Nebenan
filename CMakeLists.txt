cmake_minimum_required(VERSION 3.22)

project(nebenan
	VERSION 0.1.0
	DESCRIPTION "Polygonal real-time destruction on top of Box3D"
	LANGUAGES C CXX
)

option(NEBENAN_TESTS "Build the unit tests" ${PROJECT_IS_TOP_LEVEL})
option(NEBENAN_BENCHMARK "Build the benchmark" ${PROJECT_IS_TOP_LEVEL})
option(NEBENAN_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)

option(NEBENAN_DEMO "Build the desktop demo" ${PROJECT_IS_TOP_LEVEL})

# Zones for the Tracy profiler in Box3D and Nebenan, see README. Box3D fetches Tracy 0.13.1, the version of the viewer.
# A capture is taken from this machine only and holds no source, call stacks or other programs, and no user or host name,
# so it can be shared. It records only while a viewer is connected.
option(NEBENAN_PROFILE "Build with zones for the Tracy profiler" OFF)
option(NEBENAN_PROTOMOTIONS_SIM "Build the figures as a simulator module for ProtoMotions, tools/protomotions/sim" OFF)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

# Box3D links the static C runtime on MSVC and all targets have to agree. As a bonus the demo runs
# without the Visual C++ redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# The same numbers to the bit as GCC and Clang, in Box3D, the library, the tests and the demo. MSVC under its default
# /fp:precise computed b3SolveRevoluteJoint differently once it inlined into it (a chain of four hinges parted from GCC
# in the first step, and a figure in FigureCatchTest blew up), unoptimized or under /fp:strict it matches GCC to the bit.
# GCC and Clang get -ffp-contract=off in extern/box3d.
if(MSVC AND NOT CMAKE_C_COMPILER_ID STREQUAL "Clang")
	add_compile_options(/fp:strict)
endif()

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
	set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Box3D ships in extern/box3d at a fixed commit, so every build uses the same physics code and needs no
# download. A project that embeds Nebenan and has its own box3d::box3d target keeps that one.
# The simulator module is a shared library and takes the library and Box3D into it
if(NEBENAN_PROTOMOTIONS_SIM)
	set(CMAKE_POSITION_INDEPENDENT_CODE ON)
endif()

if(NOT TARGET box3d::box3d)
	set(BOX3D_PROFILE ${NEBENAN_PROFILE})
	if(NEBENAN_PROFILE)
		foreach(option TRACY_ON_DEMAND TRACY_ONLY_LOCALHOST TRACY_NO_BROADCAST TRACY_NO_CODE_TRANSFER TRACY_NO_CALLSTACK
				TRACY_NO_SAMPLING TRACY_NO_SYSTEM_TRACING TRACY_NO_CONTEXT_SWITCH TRACY_NO_FRAME_IMAGE TRACY_NO_VSYNC_CAPTURE)
			set(${option} ON CACHE BOOL "Set by NEBENAN_PROFILE" FORCE)
		endforeach()
	endif()

	if(CMAKE_VERSION VERSION_GREATER_EQUAL 3.25)
		add_subdirectory(extern/box3d SYSTEM)
	else()
		add_subdirectory(extern/box3d)
	endif()
endif()

add_subdirectory(src)

if(NEBENAN_TESTS)
	enable_testing()
	add_subdirectory(test)
endif()

if(NEBENAN_BENCHMARK)
	add_subdirectory(benchmark)
endif()

if(NEBENAN_PROTOMOTIONS_SIM)
	add_subdirectory(tools/protomotions/sim)
endif()

if(NEBENAN_DEMO)
	add_subdirectory(demo)

	# Start the demo by default in Visual Studio
	if(MSVC AND TARGET nebenan_demo)
		set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT nebenan_demo)
	endif()
endif()
