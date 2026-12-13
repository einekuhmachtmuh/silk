cmake_minimum_required(VERSION 3.20)
project(silk_native C)

if(NOT WIN32)
	message(FATAL_ERROR "silk_native is a Win32 / Direct3D 11.1 application. Use an x86_64 MinGW-w64 UCRT toolchain.")
endif()

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

add_executable(silk_native WIN32
	src/main.c
	src/renderer.c
	src/geometry.c
	src/jobs.c
)

target_include_directories(silk_native PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_definitions(silk_native PRIVATE
	COBJMACROS
	WIN32_LEAN_AND_MEAN
	_WIN32_WINNT=0x0602
	WINVER=0x0602
)

if(MINGW)
	target_compile_options(silk_native PRIVATE
		-O3
		-Wall
		-Wextra
		-Wno-unused-parameter
		-ffunction-sections
		-fdata-sections
	)
	target_link_options(silk_native PRIVATE -Wl,--gc-sections)
endif()

target_link_libraries(silk_native PRIVATE
	d3d11
	dxgi
	d3dcompiler
	user32
	gdi32
	kernel32
	uuid
)

add_custom_command(TARGET silk_native POST_BUILD
	COMMAND "${CMAKE_COMMAND}" -E copy_directory
		"${CMAKE_CURRENT_SOURCE_DIR}/shaders"
		"$<TARGET_FILE_DIR:silk_native>/shaders"
)

install(TARGETS silk_native RUNTIME DESTINATION .)
install(DIRECTORY shaders/ DESTINATION shaders)
