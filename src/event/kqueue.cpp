#include <event/kqueue.hpp>

#include <sys/time.h>
#include <fcntl.h>
#include <cerrno>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>
#include <unistd.h>

namespace event {
namespace {

void set_fd_flags(int fd) {
    int status_flags = ::fcntl(fd, F_GETFL);
    if(status_flags == -1 || ::fcntl(fd, F_SETFL, status_flags | O_NONBLOCK) == -1) {
        throw std::runtime_error("fcntl: unable to set O_NONBLOCK");
    }
    int descriptor_flags = ::fcntl(fd, F_GETFD);
    if(descriptor_flags == -1 || ::fcntl(fd, F_SETFD, descriptor_flags | FD_CLOEXEC) == -1) {
        throw std::runtime_error("fcntl: unable to set FD_CLOEXEC");
    }
}

std::runtime_error kevent_error(const char* operation, int error) {
    return std::runtime_error(std::string(operation) + ": " + std::strerror(error));
}

}

EventCtl::Impl::Impl() {
    this->events.resize(64);
    this->queuefd = ::kqueue();
    if(this->queuefd == -1) {
        throw std::runtime_error("kqueue failed");
    }

    try {
        int wakeup_fds[2];
        if(::pipe(wakeup_fds) == -1) {
            throw std::runtime_error("pipe failed");
        }
        this->wakeup_read_fd = wakeup_fds[0];
        this->wakeup_write_fd = wakeup_fds[1];
        set_fd_flags(this->wakeup_read_fd);
        set_fd_flags(this->wakeup_write_fd);

        struct kevent change;
        EV_SET(&change, static_cast<uintptr_t>(this->wakeup_read_fd), EVFILT_READ,
               EV_ADD | EV_ENABLE, 0, 0, nullptr);
        if(::kevent(this->queuefd, &change, 1, nullptr, 0, nullptr) == -1) {
            throw std::runtime_error("kevent: unable to register wakeup fd");
        }
    } catch(...) {
        if(this->wakeup_read_fd != -1) ::close(this->wakeup_read_fd);
        if(this->wakeup_write_fd != -1) ::close(this->wakeup_write_fd);
        ::close(this->queuefd);
        this->wakeup_read_fd = -1;
        this->wakeup_write_fd = -1;
        this->queuefd = -1;
        throw;
    }
}

EventCtl::Impl::~Impl() {
    if(this->wakeup_read_fd != -1) ::close(this->wakeup_read_fd);
    if(this->wakeup_write_fd != -1) ::close(this->wakeup_write_fd);
    if(this->queuefd != -1) ::close(this->queuefd);
}

void EventCtl::Impl::apply_changes(int fd, uint32_t old_flags, uint32_t new_flags,
                                   IEventHandler* handler) {
    struct kevent changes[2];
    int count = 0;
    const auto add_change = [&](short filter, bool was_enabled, bool enabled) {
        if(!was_enabled && !enabled) return;

        unsigned short flags = enabled ? static_cast<unsigned short>(EV_ADD | EV_ENABLE)
                                       : static_cast<unsigned short>(EV_DELETE);
        if(enabled && (new_flags & EPOLLET) != 0) {
            flags = static_cast<unsigned short>(flags | EV_CLEAR);
        }
        EV_SET(&changes[count++], static_cast<uintptr_t>(fd), filter, flags, 0, 0, handler);
    };

    add_change(EVFILT_READ, (old_flags & EPOLLIN) != 0, (new_flags & EPOLLIN) != 0);
    add_change(EVFILT_WRITE, (old_flags & EPOLLOUT) != 0, (new_flags & EPOLLOUT) != 0);
    if(count == 0) return;

    struct kevent results[2];
    struct timespec timeout {};
    int result_count = ::kevent(this->queuefd, changes, count, results, 2, &timeout);
    if(result_count == -1) {
        throw kevent_error("kevent change failed", errno);
    }

    for(int i = 0; i < result_count; ++i) {
        if((results[i].flags & EV_ERROR) != 0) {
            int error = static_cast<int>(results[i].data);
            if(error != 0) throw kevent_error("kevent change failed", error);
        } else {
            this->pending_events.push_back(results[i]);
        }
    }
}

EventCtl::EventCtl() : impl(std::make_unique<Impl>()) {}

EventCtl::~EventCtl() = default;

void EventCtl::add(int fd, uint32_t flags, IEventHandler& callback) {
    if(fd < 0) throw std::out_of_range("fd out of range");
    if(this->impl->registrations.contains(fd)) {
        throw std::runtime_error("kevent: descriptor is already registered");
    }
    this->impl->apply_changes(fd, 0, flags, &callback);
    this->impl->registrations.emplace(fd, Impl::Registration{flags, &callback});
}

void EventCtl::del(int fd) {
    const auto found = this->impl->registrations.find(fd);
    if(found == this->impl->registrations.end()) {
        throw std::runtime_error("kevent: descriptor is not registered");
    }
    this->impl->apply_changes(fd, found->second.flags, 0, found->second.handler);
    this->impl->registrations.erase(found);
}

void EventCtl::mod(int fd, uint32_t flags) {
    const auto found = this->impl->registrations.find(fd);
    if(found == this->impl->registrations.end()) {
        throw std::runtime_error("kevent: descriptor is not registered");
    }
    this->impl->apply_changes(fd, found->second.flags, flags, found->second.handler);
    found->second.flags = flags;
}

void EventCtl::set(int fd, uint32_t flag) {
    const auto found = this->impl->registrations.find(fd);
    if(found == this->impl->registrations.end()) {
        throw std::runtime_error("kevent: descriptor is not registered");
    }
    const uint32_t flags = found->second.flags | flag;
    this->impl->apply_changes(fd, found->second.flags, flags, found->second.handler);
    found->second.flags = flags;
}

void EventCtl::unset(int fd, uint32_t flag) {
    const auto found = this->impl->registrations.find(fd);
    if(found == this->impl->registrations.end()) {
        throw std::runtime_error("kevent: descriptor is not registered");
    }
    const uint32_t flags = found->second.flags & ~flag;
    this->impl->apply_changes(fd, found->second.flags, flags, found->second.handler);
    found->second.flags = flags;
}

void EventCtl::run() {
    this->impl->running = true;
    while(this->impl->running) {
        int event_count;
        if(this->impl->pending_events.empty()) {
            event_count = ::kevent(this->impl->queuefd, nullptr, 0, this->impl->events.data(),
                                   static_cast<int>(this->impl->events.size()), nullptr);
            if(event_count == -1) {
                if(errno == EINTR) continue;
                throw std::runtime_error("kevent wait failed");
            }
        } else {
            event_count = 0;
            while(event_count < static_cast<int>(this->impl->events.size()) &&
                  !this->impl->pending_events.empty()) {
                this->impl->events[static_cast<size_t>(event_count++)] =
                    this->impl->pending_events.front();
                this->impl->pending_events.pop_front();
            }
        }

        for(int i = 0; i < event_count; ++i) {
            const struct kevent& current = this->impl->events[static_cast<size_t>(i)];
            if(current.ident == static_cast<uintptr_t>(this->impl->wakeup_read_fd)) {
                char buffer[64];
                while(::read(this->impl->wakeup_read_fd, buffer, sizeof(buffer)) > 0) {}
                this->impl->running = false;
                continue;
            }

            auto* handler = static_cast<IEventHandler*>(current.udata);
            if(handler == nullptr) continue;
            if((current.flags & EV_ERROR) != 0) handler->on_err(*this);
            else if((current.flags & EV_EOF) != 0 &&
                    (current.filter != EVFILT_READ || current.data == 0)) {
                handler->on_hup(*this);
            } else if(current.filter == EVFILT_READ) handler->on_read(*this);
            else if(current.filter == EVFILT_WRITE) handler->on_write(*this);
        }
    }
}

void EventCtl::stop() {
    if(this->impl->wakeup_write_fd == -1) return;
    const char signal = 1;
    ssize_t written;
    do {
        written = ::write(this->impl->wakeup_write_fd, &signal, sizeof(signal));
    } while(written == -1 && errno == EINTR);
    if(written == -1 && errno != EAGAIN && errno != EWOULDBLOCK) {
        throw std::runtime_error("write wakeup pipe failed");
    }
}

}
