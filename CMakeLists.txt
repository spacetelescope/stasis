cmake_minimum_required(VERSION 3.15)
project(STASIS C)
list(APPEND CMAKE_MODULE_PATH "${CMAKE_SOURCE_DIR}/cmake")

include(GNUInstallDirs)
include(GitVersion)
get_version_from_git()
configure_file(
	${CMAKE_SOURCE_DIR}/include/version.h.in
	${CMAKE_BINARY_DIR}/include/version.h
)
message("-- STASIS version: ${PROJECT_VERSION} (${PROJECT_VERSION_BRANCH})")

set(nix_cflags -Wall -Wextra -fPIC -D_GNU_SOURCE)
set(win_cflags /Wall)
set(CMAKE_C_STANDARD 99)
find_package(LibXml2)
find_package(CURL)

option(ASAN "Address Analyzer" OFF)
set(ASAN_OPTIONS "-fsanitize=address,null,undefined")
message(CHECK_START "Enable Address Analyzer (ASAN)")
if (ASAN)
	message(CHECK_PASS "Yes")
	add_compile_options(${ASAN_OPTIONS} -fno-omit-frame-pointer -g)
	add_link_options(${ASAN_OPTIONS})
else()
	message(CHECK_FAIL "No")
endif()

pkg_check_modules(ZIP libzip)
if (NOT ZIP_FOUND)
	message(FATAL_ERROR "libzip is required (https://libzip.org)")
endif ()

include_directories(${ZIP_INCLUDEDIR})
link_directories(${ZIP_LIBRARY_DIRS})
include_directories(${CURL_INCLUDE_DIR})
link_libraries(CURL::libcurl)
include_directories(${LIBXML2_INCLUDE_DIR})
link_libraries(LibXml2::LibXml2)

option(FORTIFY_SOURCE OFF)
if (FORTIFY_SOURCE)
	set(nix_cflags ${nix_cflags} -O3 -D_FORTIFY_SOURCE=3 -fstack-protector-strong)
endif ()

# Toggle extremely verbose output
option(DEBUG_MESSAGES OFF)
if (DEBUG_MESSAGES)
	set(nix_cflags ${nix_cflags} -DDEBUG)
endif()

if (CMAKE_C_COMPILER_ID STREQUAL "GNU")
	add_compile_options(${nix_cflags})
elseif (CMAKE_C_COMPILER_ID MATCHES "Clang")
	add_compile_options(${nix_cflags})
elseif (CMAKE_C_COMPILER_ID STREQUAL "MSVC")
	add_compile_options(${win_cflags})
endif()
message(CHECK_START "Compiler flags: ${nix_cflags}")

set(core_INCLUDE ${CMAKE_CURRENT_SOURCE_DIR}/src/lib/core/include)
set(delivery_INCLUDE ${CMAKE_CURRENT_SOURCE_DIR}/src/lib/delivery/include)
set(extern_parson_INCLUDE ${CMAKE_CURRENT_SOURCE_DIR}/extern/parson/include)
set(SYSCONFDIR "${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_SYSCONFDIR}")
configure_file(${PROJECT_SOURCE_DIR}/include/config.h.in ${CMAKE_CURRENT_BINARY_DIR}/include/config.h @ONLY)
include_directories(${PROJECT_BINARY_DIR}/include)
add_subdirectory(extern)
add_subdirectory(src)

# Toggle regression testing on/off
option(TESTS_RT ON)

# Toggle testing
option(TESTS OFF)
message(CHECK_START "Run unit tests")
if (TESTS)
	message(CHECK_PASS "yes")
	enable_testing()

	message(CHECK_START "Verbose test output")
	option(TESTS_VERBOSE OFF)
	if (TESTS_VERBOSE)
		message(CHECK_PASS "yes")
	else()
		message(CHECK_PASS "no")
	endif()

	message(CHECK_START "Run regression tests")
	if (TESTS_RT)
		message(CHECK_PASS "yes")
	else()
		message(CHECK_PASS "no")
	endif()

	set(CACHE{STCUNIT_VERSION}
			TYPE STRING
			HELP "STCUNIT version to install"
			VALUE "1.1.1")
	set(CACHE{STCUNIT_ARCHIVE_REFTYPE}
			TYPE STRING
			HELP "heads (i.e. branches) or refs (i.e. tags)"
			VALUE "tags")
	set(STCUNIT_ARCHIVE ${STCUNIT_VERSION}.tar.gz)
	set(STCUNIT_DIR stcunit-${STCUNIT_VERSION})
	set(STCUNIT_DEST ${CMAKE_BINARY_DIR})

	if(NOT EXISTS "${STCUNIT_DEST}/${STCUNIT_DIR}")
		message(STATUS "Downloading ${STCUNIT_DIR}")
		file(DOWNLOAD https://github.com/spacetelescope/stcunit/archive/refs/${STCUNIT_ARCHIVE_REFTYPE}/${STCUNIT_ARCHIVE} ${STCUNIT_DEST}/${STCUNIT_ARCHIVE})
		message(STATUS "Unpacking ${STCUNIT_DIR}")
		execute_process(COMMAND ${CMAKE_COMMAND} -E tar -xvf "${STCUNIT_ARCHIVE}"
				WORKING_DIRECTORY "${STCUNIT_DEST}"
				RESULT_VARIABLE STCUNIT_USABLE)
		if (NOT STCUNIT_USABLE EQUAL 0)
			message(FATAL_ERROR "Unpack failed in ${CMAKE_BINARY_DIR}")
		endif()
	endif()
	message(STATUS "Using STCUNIT v${STCUNIT_VERSION} in ${STCUNIT_DEST}/${STCUNIT_DIR}")
	include_directories(${STCUNIT_DEST}/${STCUNIT_DIR})
	add_subdirectory(tests)
else()
	message(CHECK_PASS "no")
endif()

install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/stasis_pandoc.css DESTINATION ${CMAKE_INSTALL_SYSCONFDIR}/stasis)
install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/stasis.ini DESTINATION ${CMAKE_INSTALL_SYSCONFDIR}/stasis)
install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/mission DESTINATION ${CMAKE_INSTALL_SYSCONFDIR}/stasis)
install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/schema DESTINATION ${CMAKE_INSTALL_SYSCONFDIR}/stasis)
