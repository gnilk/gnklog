cmake_minimum_required(VERSION 3.13)
project(gnklog)

# Are we built on our own, or pulled in by someone else (FetchContent/add_subdirectory)?
# note: PROJECT_IS_TOP_LEVEL does the same but requires CMake 3.21
if (CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    set(GNKLOG_IS_TOP_LEVEL ON)
else()
    set(GNKLOG_IS_TOP_LEVEL OFF)
endif()

# I just want a small set of features (field initializers) and perhaps change some stuff to use std:span as well
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED True)

option(LOG_HAVE_NEWLINE "Append newline to strings" ON)
option(LOG_HAVE_FMT "Never use the bundled fmt, see README.md" OFF)
# LOG_FMT_DIR is deliberately not declared here, 'set(... CACHE)' would wipe the value from a consumer using plain 'set'

#
# Which fmt to use, first match wins:
#   1) The target fmt::fmt exists already - the consumer has added fmt before us
#   2) LOG_HAVE_FMT + LOG_FMT_DIR - only the headers are used, the consumer must link with fmt
#   3) LOG_HAVE_FMT - an installed fmt, through find_package
#   4) The bundled version
#
# fmt is part of our public headers, so whatever is selected here is PUBLIC and reaches the consumer as well.
#
# Do NOT mark the fmt include directories as SYSTEM. On macOS the compiler searches /usr/local/include before any
# '-isystem' directory (unless a sysroot is given), an old fmt installed there would be used instead of the selected one.
#
set(GNKLOG_FMT_HEADERS_ONLY OFF)
if (TARGET fmt::fmt)
    message(STATUS "gnklog using fmt from existing target fmt::fmt")
    set(GNKLOG_FMT_TARGET fmt::fmt)
elseif (LOG_HAVE_FMT AND LOG_FMT_DIR)
    if (NOT EXISTS "${LOG_FMT_DIR}/include/fmt/format.h")
        message(FATAL_ERROR "gnklog: no fmt in LOG_FMT_DIR (${LOG_FMT_DIR}), expected include/fmt/format.h")
    endif()
    message(STATUS "gnklog using external fmt headers from ${LOG_FMT_DIR}")
    add_library(gnk_log_fmt INTERFACE)
    target_include_directories(gnk_log_fmt INTERFACE "${LOG_FMT_DIR}/include")
    set(GNKLOG_FMT_TARGET gnk_log_fmt)
    set(GNKLOG_FMT_HEADERS_ONLY ON)
elseif (LOG_HAVE_FMT)
    find_package(fmt CONFIG REQUIRED)
    message(STATUS "gnklog using installed fmt ${fmt_VERSION} from ${fmt_DIR}")
    # Imported targets are only visible in this directory by default, the consumer needs it when linking gnklog
    set_target_properties(fmt::fmt PROPERTIES IMPORTED_GLOBAL TRUE)
    # Imported targets are SYSTEM by default, see above (needs CMake 3.25, ignored by older versions)
    set_target_properties(fmt::fmt PROPERTIES SYSTEM FALSE)
    set(GNKLOG_FMT_TARGET fmt::fmt)
else()
    message(STATUS "gnklog using bundled fmt")
    # note: name is not fmt because it will clash with other projects importing this library
    add_library(gnk_log_fmt STATIC src/ext/fmt/format.cc)
    set_target_properties(gnk_log_fmt PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_include_directories(gnk_log_fmt PUBLIC src/ext)
    if (MSVC)
        # fmt refuses to compile without this (fmt's own CMake file does the same)
        target_compile_options(gnk_log_fmt PUBLIC $<$<COMPILE_LANGUAGE:CXX>:/utf-8>)
    endif()
    set(GNKLOG_FMT_TARGET gnk_log_fmt)
endif()



# Variables are inherited from the project including us, 'src' might already have content
set(src)
set(src_utest)

# main source for logger library
list(APPEND src src/logger.h)       ## <- old header

list(APPEND src src/gnklog.cpp src/gnklog.h)
list(APPEND src src/Log.cpp src/Log.h)
list(APPEND src src/LogCache.cpp src/LogCache.h)
list(APPEND src src/LogCore.cpp src/LogCore.h)
list(APPEND src src/LogConsoleSink.cpp src/LogConsoleSink.h)
list(APPEND src src/LogEvent.cpp src/LogEvent.h)
list(APPEND src src/LogFileSink.cpp src/LogFileSink.h)
list(APPEND src src/LogInstance.h)
list(APPEND src src/LogInternal.h)
list(APPEND src src/LogIPCStreamBase.cpp src/LogIPCStreamBase.h)
list(APPEND src src/LogIPCQueue.cpp src/LogIPCQueue.h)
list(APPEND src src/LogManager.cpp src/LogManager.h)
list(APPEND src src/LogSafeQueue.h)
list(APPEND src src/LogSink.cpp src/LogSink.h)

if (UNIX)
    list(APPEND src src/LogIPCFifoUnix.cpp src/LogIPCFifoUnix.h)
    list(APPEND src src/LogIPCPipeUnix.cpp src/LogIPCPipeUnix.h)
elseif (WIN32)

endif()

# unit test source code
list(APPEND src_utest src/utests/test_gnklog.cpp)
list(APPEND src_utest src/utests/test_logcache.cpp)
list(APPEND src_utest src/utests/test_logger.cpp)
list(APPEND src_utest src/utests/test_logipc.cpp)
list(APPEND src_utest src/utests/test_logmanager.cpp)
list(APPEND src_utest src/utests/test_threading.cpp)

# the sinks are written from a thread, some platforms must link with a library for this
find_package(Threads REQUIRED)

# the library
add_library(gnklog STATIC ${src})
add_library(gnklog::gnklog ALIAS gnklog)
# we are often linked into shared libraries
set_target_properties(gnklog PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(gnklog PUBLIC src)
target_link_libraries(gnklog PUBLIC ${GNKLOG_FMT_TARGET} Threads::Threads)

# unit tests, a shared library executed by 'trun'
# The target always exists but consumers don't build it unless they ask for it
add_library(gnklog_utest SHARED ${src} ${src_utest})
if (NOT GNKLOG_IS_TOP_LEVEL)
    set_target_properties(gnklog_utest PROPERTIES EXCLUDE_FROM_ALL TRUE)
endif()
# 'trun' has gnklog linked in. On macOS inline/template functions (like Log::Debug<...>) are otherwise shared between the
# executable and this library, the tests would then run the code in 'trun' instead of ours.
set_target_properties(gnklog_utest PROPERTIES VISIBILITY_INLINES_HIDDEN ON)
target_include_directories(gnklog_utest PRIVATE src)
target_compile_definitions(gnklog_utest PRIVATE TRUN_USE_V1)
target_link_libraries(gnklog_utest PRIVATE ${GNKLOG_FMT_TARGET} Threads::Threads)
if (GNKLOG_FMT_HEADERS_ONLY)
    # No fmt library to link with, compile it into the tests
    target_compile_definitions(gnklog_utest PRIVATE FMT_HEADER_ONLY)
endif()

# In case fmt::fmt is an imported target, see the note about SYSTEM above
set_target_properties(gnklog gnklog_utest PROPERTIES NO_SYSTEM_FROM_IMPORTED TRUE)

if (LOG_HAVE_NEWLINE)
    target_compile_definitions(gnklog PRIVATE LOG_HAVE_NEWLINE)
    target_compile_definitions(gnklog_utest PRIVATE LOG_HAVE_NEWLINE)
endif()

if (UNIX)
    target_compile_options(gnklog PRIVATE -Wall -Wextra -Wshadow -Wpedantic)
    target_compile_options(gnklog_utest PRIVATE -Wall -Wextra -Wshadow -Wpedantic -Wno-unused-parameter)
    # testinterface.h (from testrunner) is in /usr/local/include, which is not searched by default with the macOS SDK.
    # Must be searched last (-idirafter), there might be another version of fmt in there..
    target_compile_options(gnklog_utest PRIVATE -idirafter /usr/local/include)
elseif (WIN32)
    # win32 stuff here...
endif()
