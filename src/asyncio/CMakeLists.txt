add_library(asyncio STATIC
    net.hpp
    net.cpp
)

find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(LIBURING QUIET IMPORTED_TARGET liburing)
endif()

if(TARGET PkgConfig::LIBURING)
    set(LIBURING_TARGET PkgConfig::LIBURING)
else()
    find_path(LIBURING_INCLUDE_DIR NAMES liburing.h)
    find_library(LIBURING_LIBRARY NAMES uring)

    if(NOT LIBURING_INCLUDE_DIR OR NOT LIBURING_LIBRARY)
        message(FATAL_ERROR "liburing was not found. Install liburing development files or configure with -DBUILD_BENCHMARKS=OFF.")
    endif()

    add_library(liburing::liburing UNKNOWN IMPORTED)
    set_target_properties(liburing::liburing PROPERTIES
        IMPORTED_LOCATION "${LIBURING_LIBRARY}"
        INTERFACE_INCLUDE_DIRECTORIES "${LIBURING_INCLUDE_DIR}"
    )
    set(LIBURING_TARGET liburing::liburing)
endif()

target_include_directories(asyncio PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(asyncio PRIVATE ${LIBURING_TARGET})