include_guard(GLOBAL)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
	set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

option(ENABLE_SANITIZERS "Enable runtime sanitizers" ON)
option(ENABLE_WERROR "Treat warnings as errors" OFF)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
	add_compile_options(
								-Wall
								-Wextra
								-Wpedantic
								-Wshadow
								-Wconversion
								-Wsign-conversion
								-Wdouble-promotion
								-Wformat=2
								-Wundef
								-Wcast-align
								-Wcast-qual
								-Wpointer-arith
								-Wmissing-declarations
								-Wswitch-enum
								-Wimplicit-fallthrough
								-Wnull-dereference
								-Wredundant-decls
								-Wvla

								-Wnon-virtual-dtor
								-Wold-style-cast
								-Woverloaded-virtual
								-Wdelete-non-virtual-dtor
								-Wextra-semi

								$<$<CONFIG:Debug>:-O0>
								$<$<CONFIG:Debug>:-g3>
								$<$<CONFIG:Debug>:-ggdb>
								$<$<CONFIG:Debug>:-fno-omit-frame-pointer>
								$<$<CONFIG:Debug>:-fno-optimize-sibling-calls>
								$<$<CONFIG:Debug>:-fno-inline>
								$<$<CONFIG:Debug>:-fstack-protector-strong>

								$<$<CONFIG:Release>:-O3>

								$<$<CONFIG:RelWithDebInfo>:-O2>
								$<$<CONFIG:RelWithDebInfo>:-g>
								$<$<CONFIG:RelWithDebInfo>:-fno-omit-frame-pointer>

								$<$<CONFIG:MinSizeRel>:-Os>
				)

	if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
		add_compile_options(
												-Wduplicated-cond
												-Wduplicated-branches
												-Wlogical-op
												-Wuseless-cast
								)
	endif()

	add_compile_definitions(
								$<$<CONFIG:Debug>:_GLIBCXX_ASSERTIONS>
				)

	if(ENABLE_SANITIZERS)
		add_compile_options(
												$<$<CONFIG:Debug>:-fsanitize=address,undefined>
												$<$<CONFIG:Debug>:-fsanitize-address-use-after-scope>
												$<$<CONFIG:Debug>:-fno-sanitize-recover=all>
								)

		add_link_options(
												$<$<CONFIG:Debug>:-fsanitize=address,undefined>
								)
	endif()

	if(ENABLE_WERROR)
		add_compile_options(-Werror)
	endif()
endif()
