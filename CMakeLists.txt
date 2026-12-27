cmake_minimum_required(VERSION 4.5)

project(
	WAYLAND_CAPTURE_SOFTWARE
	VERSION 0.1.0
	LANGUAGES CXX)

include(cmake/CompileFlags.cmake)

find_package(PkgConfig REQUIRED)
pkg_check_modules(SYSTEMD REQUIRED IMPORTED_TARGET libsystemd)
pkg_check_modules(VIDEO REQUIRED IMPORTED_TARGET
	libpipewire-0.3 libavcodec libavformat libavutil libswscale)

add_executable(Recorder WCS/main.cc WCS/Application.cc)

target_link_libraries(Recorder PRIVATE PkgConfig::SYSTEMD PkgConfig::VIDEO)
