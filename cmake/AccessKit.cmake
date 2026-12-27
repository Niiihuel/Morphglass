# Created by niihuel on 2026/12/27.
# Copyright (c) 2026 niihuel. All rights reserved.

# AccessKit, which speaks to the screen readers of each desktop (Documentation/Roadmap.md). Its release for C has
# the library already built; a copy found through CMAKE_PREFIX_PATH or accesskit_DIR is used instead.
find_package(accesskit CONFIG QUIET)
if(NOT accesskit_FOUND)
    set(accesskit_name accesskit-c-0.24.0)
    set(accesskit_folder "${CMAKE_CURRENT_SOURCE_DIR}/External/AccessKit")
    # The archive has the libraries of every platform.
    if(WIN32)
        set(accesskit_libraries lib/windows)
        set(accesskit_patterns lib/windows/*/shared/*.dll lib/windows/*/shared/*.lib lib/windows/*/shared/*.a)
    else()
        set(accesskit_libraries lib/linux/x86_64/static)
        set(accesskit_patterns lib/linux/x86_64/static/*)
    endif()
    if(NOT EXISTS "${accesskit_folder}/${accesskit_name}/${accesskit_libraries}")
        message(STATUS "Fetching AccessKit into ${accesskit_folder}...")
        set(accesskit_archive "${CMAKE_CURRENT_BINARY_DIR}/${accesskit_name}.zip")
        file(DOWNLOAD
            "https://github.com/AccessKit/accesskit-c/releases/download/0.24.0/${accesskit_name}.zip"
            "${accesskit_archive}"
            EXPECTED_HASH SHA256=648da01c966ad94aef91d15b3af3ffb1f988c137368608b441e3ca4e949cc186
            TLS_VERIFY ON
        )
        list(APPEND accesskit_patterns *.cmake include/* LICENSE*)
        list(TRANSFORM accesskit_patterns PREPEND "${accesskit_name}/")
        file(ARCHIVE_EXTRACT INPUT "${accesskit_archive}" DESTINATION "${accesskit_folder}"
            PATTERNS ${accesskit_patterns})
        file(REMOVE "${accesskit_archive}")
    endif()
    find_package(accesskit REQUIRED CONFIG PATHS "${accesskit_folder}/${accesskit_name}" NO_DEFAULT_PATH)
endif()

# It is made with Rust, whose runtime collides with that of an application that has another library made with it,
# and whose floor and the like would replace the system's. Windows keeps them apart in a library beside the
# executable (`accesskit-shared`).
if(WIN32)
    return()
endif()

# On Linux only its own functions stay visible.
set(accesskit_object "${CMAKE_CURRENT_BINARY_DIR}/accesskit.o")
add_custom_command(OUTPUT "${accesskit_object}"
    COMMAND "${CMAKE_CXX_COMPILER}" -r -nostdlib
        -Wl,--force-group-allocation -Wl,-u,accesskit_unix_adapter_new
        -o "${accesskit_object}" "$<TARGET_FILE:accesskit-static>"
    COMMAND "${CMAKE_OBJCOPY}" --strip-debug --wildcard "--keep-global-symbol=accesskit_*" "${accesskit_object}"
    DEPENDS "$<TARGET_FILE:accesskit-static>"
    VERBATIM
)
