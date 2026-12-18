include(CheckCXXSourceCompiles)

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
]=] EVENTCTL_HAS_KQUEUE)

if(EVENTCTL_HAS_KQUEUE)
    add_library(eventlib STATIC
        events.hpp
        kqueue.hpp
        kqueue.cpp
    )
    message(STATUS "EventCtl backend: kqueue")
else()
    check_cxx_source_compiles([=[
        #include <sys/epoll.h>
        int main() { return epoll_create1(EPOLL_CLOEXEC) == -1; }
    ]=] EVENTCTL_HAS_EPOLL)
    if(NOT EVENTCTL_HAS_EPOLL)
        message(FATAL_ERROR "EventCtl requires either kqueue or epoll support")
    endif()

    add_library(eventlib STATIC
        events.hpp
        events.cpp
    )
    message(STATUS "EventCtl backend: epoll")
endif()

target_include_directories(eventlib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)