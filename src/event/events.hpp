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

#pragma once

#include <cstdint>
#include <memory>

#if __has_include(<sys/epoll.h>)
#include <sys/epoll.h>
#else
#ifndef EPOLLIN
#define EPOLLIN 0x001
#endif
#ifndef EPOLLOUT
#define EPOLLOUT 0x004
#endif
#ifndef EPOLLERR
#define EPOLLERR 0x008
#endif
#ifndef EPOLLHUP
#define EPOLLHUP 0x010
#endif
#ifndef EPOLLET
#define EPOLLET (1U << 31)
#endif
#endif

namespace event {

class IEventHandler;

class EventCtl {
public:
    EventCtl();
    EventCtl(const EventCtl&) = delete;
    EventCtl(EventCtl&&) = delete;
    ~EventCtl();

    EventCtl& operator = (const EventCtl&) = delete;
    EventCtl& operator = (EventCtl&&) = delete;

    void add(int fd, uint32_t flags, IEventHandler& callback);
    void del(int fd);
    void mod(int fd, uint32_t flags);

    void set(int fd, uint32_t flag);
    void unset(int fd, uint32_t flag);

    void run();
    void stop();

private:
    class Impl;
    std::unique_ptr<Impl> impl;
};

class IEventHandler {
public:
    virtual void on_read(EventCtl&  ctl) = 0;
    virtual void on_write(EventCtl& ctl) = 0;
    virtual void on_hup(EventCtl&   ctl) = 0;
    virtual void on_err(EventCtl&   ctl) = 0;

    virtual int fd() const = 0;

    virtual ~IEventHandler() = default;
};

}