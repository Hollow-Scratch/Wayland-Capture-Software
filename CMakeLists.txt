cmake_minimum_required(VERSION 4.5)

project(
	WAYLAND_CAPTURE_SOFTWARE
	VERSION
	0.1.0
	LANGUAGES
	CXX
)

include(cmake/CompileFlags.cmake)

add_executable(Recorder WCS/main.cc WCS/Application.cc)
