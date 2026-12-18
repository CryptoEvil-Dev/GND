/*
 * GND - GND Never Dies
 * Copyright (C) 2026 Daniil Kulikovsky (CryptoEvil-Dev)
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU Affero General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU Affero General Public License for more details.
 *
 * You should have received a copy of the GNU Affero General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include <event/events.hpp>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <sys/resource.h>
#include <stdexcept>
#include <cstdint>
#include <cerrno>
#include <unistd.h>
#include <vector>

namespace event {

class EventCtl::Impl {
public:
    Impl() {
        this->events.resize(64);
        struct rlimit rl;
        if(getrlimit(RLIMIT_NOFILE, &rl) == 0) {
            this->local_ev.resize(static_cast<size_t>(rl.rlim_cur));
        } else {
            this->local_ev.resize(65535);
        }

        this->epfd = epoll_create1(EPOLL_CLOEXEC);
        if(this->epfd == -1) {
            throw std::runtime_error("epoll_create1 failed");
        }

        this->wakeupfd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
        if(this->wakeupfd == -1) {
            ::close(this->epfd);
            this->epfd = -1;
            throw std::runtime_error("eventfd failed");
        }
        struct ::epoll_event ev {};
        ev.events = EPOLLIN;
        ev.data.ptr = nullptr;
        if(epoll_ctl(this->epfd, EPOLL_CTL_ADD, this->wakeupfd, &ev) == -1) {
            ::close(this->wakeupfd);
            ::close(this->epfd);
            this->wakeupfd = -1;
            this->epfd = -1;
            throw std::runtime_error("epoll_ctl: EPOLL_CTL_ADD wakeup fd error");
        }
    }

    ~Impl() {
        if(this->wakeupfd != -1) ::close(this->wakeupfd);
        if(this->epfd != -1) ::close(this->epfd);
    }

    int epfd = -1;
    int wakeupfd = -1;
    bool running = false;
    std::vector<struct ::epoll_event> events;
    std::vector<struct ::epoll_event> local_ev;
};

EventCtl::EventCtl() : impl(std::make_unique<Impl>()) {}

EventCtl::~EventCtl() = default;

void EventCtl::add(int fd, uint32_t flags, IEventHandler& callback) {
    if(fd < 0 || static_cast<size_t>(fd) >= this->impl->local_ev.size()) {
        throw std::out_of_range("fd out of range");
    }
    struct ::epoll_event ev{};
    ev.data.ptr = &callback;
    ev.events = flags;
    if(epoll_ctl(this->impl->epfd, EPOLL_CTL_ADD, fd, &ev) == -1) {
        throw std::runtime_error("epoll_ctl: EPOLL_CTL_ADD error");
    }
    this->impl->local_ev[static_cast<size_t>(fd)] = ev;
}

void EventCtl::del(int fd) {
    if(fd < 0 || static_cast<size_t>(fd) >= this->impl->local_ev.size()) {
        throw std::out_of_range("fd out of range");
    }
    if(epoll_ctl(this->impl->epfd, EPOLL_CTL_DEL, fd, nullptr) == -1) {
        throw std::runtime_error("epoll_ctl: EPOLL_CTL_DEL error");
    }
    this->impl->local_ev[static_cast<size_t>(fd)] = {};
}

void EventCtl::mod(int fd, uint32_t flags) {
    if(fd < 0 || static_cast<size_t>(fd) >= this->impl->local_ev.size()) {
        throw std::out_of_range("fd out of range");
    }
    struct ::epoll_event ev = this->impl->local_ev[static_cast<size_t>(fd)];
    ev.events = flags;
    if(epoll_ctl(this->impl->epfd, EPOLL_CTL_MOD, fd, &ev) == -1) {
        throw std::runtime_error("epoll_ctl: EPOLL_CTL_MOD error");
    }
    this->impl->local_ev[static_cast<size_t>(fd)] = ev;
}

void EventCtl::set(int fd, uint32_t flag) {
    if(fd < 0 || static_cast<size_t>(fd) >= this->impl->local_ev.size()) {
        throw std::out_of_range("fd out of range");
    }
    struct ::epoll_event ev = this->impl->local_ev[static_cast<size_t>(fd)];
    ev.events |= flag;
    if(epoll_ctl(this->impl->epfd, EPOLL_CTL_MOD, fd, &ev) == -1) {
        throw std::runtime_error("epoll_ctl: EPOLL_CTL_MOD error");
    }
    this->impl->local_ev[static_cast<size_t>(fd)] = ev;
}

void EventCtl::unset(int fd, uint32_t flag) {
    if(fd < 0 || static_cast<size_t>(fd) >= this->impl->local_ev.size()) {
        throw std::out_of_range("fd out of range");
    }
    struct ::epoll_event ev = this->impl->local_ev[static_cast<size_t>(fd)];
    ev.events &= ~flag;
    if(epoll_ctl(this->impl->epfd, EPOLL_CTL_MOD, fd, &ev) == -1) {
        throw std::runtime_error("epoll_ctl: EPOLL_CTL_MOD error");
    }
    this->impl->local_ev[static_cast<size_t>(fd)] = ev;
}

void EventCtl::run() {
    this->impl->running = true;
    while(this->impl->running) {
        int nfds = epoll_wait(this->impl->epfd, this->impl->events.data(),
                              static_cast<int>(this->impl->events.size()), -1);
        if(nfds == -1) {
            if(errno == EINTR) continue;
            throw std::runtime_error("epoll_wait error");
        }
        for(size_t n = 0; n < static_cast<size_t>(nfds); ++n) {
            if(this->impl->events[n].data.ptr == nullptr) {
                uint64_t val;
                (void)::read(this->impl->wakeupfd, &val, sizeof(val));
                this->impl->running = false;
                continue;
            }

            auto* handler = static_cast<IEventHandler*>(this->impl->events[n].data.ptr);
            uint32_t event_flags = this->impl->events[n].events;
            if(event_flags & EPOLLIN) handler->on_read(*this);
            else if(event_flags & EPOLLOUT) handler->on_write(*this);
            else if(event_flags & EPOLLHUP) handler->on_hup(*this);
            else if(event_flags & EPOLLERR) handler->on_err(*this);
        }
    }
}

void EventCtl::stop() {
    if(this->impl->wakeupfd == -1) return;
    uint64_t value = 1;
    (void)::write(this->impl->wakeupfd, &value, sizeof(value));
}

}
