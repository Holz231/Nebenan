# Nebenan desktop demo: sokol (D3D11 on Windows, Metal on macOS, OpenGL on Linux) and Dear ImGui, both in
# extern/. The sokol headers come with Box3D, so the demo uses exactly the version Box3D's samples use.

if(APPLE)
	enable_language(OBJC)
endif()

if(UNIX AND NOT APPLE)
	find_package(OpenGL QUIET)
	find_package(X11 QUIET)
	find_package(Threads REQUIRED)
	if(NOT OPENGL_FOUND OR NOT X11_FOUND OR NOT X11_Xi_FOUND OR NOT X11_Xcursor_FOUND)
		message(WARNING "Skipping the Nebenan demo: install the OpenGL, X11, Xi and Xcursor development packages "
			"(for example libgl-dev libx11-dev libxi-dev libxcursor-dev).")
		return()
	endif()
endif()

set(NEBENAN_IMGUI_DIR "${PROJECT_SOURCE_DIR}/extern/imgui")
add_library(nebenan_imgui STATIC
	${NEBENAN_IMGUI_DIR}/imgui.cpp
	${NEBENAN_IMGUI_DIR}/imgui_draw.cpp
	${NEBENAN_IMGUI_DIR}/imgui_tables.cpp
	${NEBENAN_IMGUI_DIR}/imgui_widgets.cpp
)
target_include_directories(nebenan_imgui SYSTEM PUBLIC ${NEBENAN_IMGUI_DIR})
set_target_properties(nebenan_imgui PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)

set(NEBENAN_SOKOL_DIR "${PROJECT_SOURCE_DIR}/extern/box3d/extern/sokol")

set(NEBENAN_DEMO_FILES
	demo.cpp
	fight_idle.h
	gamepad.c
	gamepad.h
	kick.h
	imgui_impl.cpp
	math3d.h
	renderer.cpp
	renderer.h
	screenshot.c
	sokol_impl.c
	system_info.cpp
	system_info.h
	shaders/scene.glsl
	shaders/generated/scene.glsl.h
)

add_executable(nebenan_demo ${NEBENAN_DEMO_FILES})
target_include_directories(nebenan_demo PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
# Clips that must not go into the repository, as those made from assets whose license lets a game ship them but not
# hand them on, in demo/private, which .gitignore keeps out, see tools/mannequin/README.md: with private_walk.h and
# private_run.h there the player figure walks and runs after them instead of the recorded clips of the project, and with
# private_idle.h there that is its idle clip from the start, "Privat" under "Stand"
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/private/private_walk.h" AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/private/private_run.h")
	target_compile_definitions(nebenan_demo PRIVATE NEBENAN_PRIVATE_GAIT)
	message(STATUS "Nebenan demo: gait clips of demo/private")
endif()
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/private/private_idle.h")
	target_compile_definitions(nebenan_demo PRIVATE NEBENAN_PRIVATE_IDLE)
	message(STATUS "Nebenan demo: idle clip of demo/private")
endif()
target_include_directories(nebenan_demo SYSTEM PRIVATE ${NEBENAN_SOKOL_DIR})
target_link_libraries(nebenan_demo PRIVATE nebenan nebenan_imgui)
set_target_properties(nebenan_demo PROPERTIES
	CXX_STANDARD 17
	CXX_STANDARD_REQUIRED ON
	C_STANDARD 17
	VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)
set_source_files_properties(shaders/scene.glsl PROPERTIES HEADER_FILE_ONLY TRUE)

# With the zones for Tracy the script that records the demolition goes next to the demo, as in the download
if(NEBENAN_PROFILE AND WIN32)
	add_custom_command(TARGET nebenan_demo POST_BUILD
		COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/Tracy-Aufnahme.bat"
			"$<TARGET_FILE_DIR:nebenan_demo>")
endif()

if(WIN32)
	target_compile_definitions(nebenan_demo PRIVATE SOKOL_D3D11 NOMINMAX)
	target_link_libraries(nebenan_demo PRIVATE d3d11 dxgi dxguid user32 gdi32 shell32 ole32)
	if(MSVC)
		# A windowed program without console, main() stays the entry point
		target_link_options(nebenan_demo PRIVATE /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup)
	elseif(MINGW)
		target_link_options(nebenan_demo PRIVATE -mwindows)
	endif()
elseif(APPLE)
	target_compile_definitions(nebenan_demo PRIVATE SOKOL_METAL)
	set_source_files_properties(sokol_impl.c PROPERTIES LANGUAGE OBJC COMPILE_OPTIONS "-fobjc-arc")
	target_link_libraries(nebenan_demo PRIVATE
		"-framework Foundation" "-framework Cocoa" "-framework QuartzCore" "-framework Metal" "-framework MetalKit")
else()
	target_compile_definitions(nebenan_demo PRIVATE SOKOL_GLCORE)
	target_link_libraries(nebenan_demo PRIVATE OpenGL::GL X11::X11 X11::Xi X11::Xcursor Threads::Threads ${CMAKE_DL_LIBS} m)
endif()

source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}" FILES ${NEBENAN_DEMO_FILES})
