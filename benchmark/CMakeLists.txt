    check_cxx_source_compiles([=[
    #include <sys/types.h>
    #include <sys/event.h>
    int main() {
        int fd = kqueue();
        if (fd >= 0) {
            struct kevent event;
            return kevent(fd, &event, 0, &event, 1, nullptr) == -1;
        }
        return 0;
    }
]=] KQUEUE)

if(KQUEUE)
    add_executable(epoll_bench epoll_bench.cpp)
    target_link_libraries(epoll_bench PRIVATE
        netlib
        eventlib
        ${LIBURING_TARGET}
    )
else()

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

add_executable(epoll_bench epoll_bench.cpp)
add_executable(io_uring_bench io_uring_bench.cpp)
target_link_libraries(epoll_bench PRIVATE
    netlib
    eventlib
    ${LIBURING_TARGET}
)

target_link_libraries(io_uring_bench PRIVATE
    netlib
    ${LIBURING_TARGET}
)

set_target_properties(epoll_bench PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/benchmark"
)

# Multi-configuration generators otherwise append a configuration directory.
foreach(config DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
    set_target_properties(epoll_bench PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY_${config} "${CMAKE_BINARY_DIR}/benchmark"
    )
endforeach()
endif()