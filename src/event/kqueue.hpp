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

#include <event/events.hpp>
#include <sys/event.h>

#include <deque>
#include <unordered_map>
#include <vector>

namespace event {

class EventCtl::Impl {
public:
    Impl();
    ~Impl();

    int queuefd = -1;
    int wakeup_read_fd = -1;
    int wakeup_write_fd = -1;
    bool running = false;
    std::vector<struct kevent> events;
    std::deque<struct kevent> pending_events;

    struct Registration {
        uint32_t flags;
        IEventHandler* handler;
    };
    std::unordered_map<int, Registration> registrations;

    void apply_changes(int fd, uint32_t old_flags, uint32_t new_flags, IEventHandler* handler);
};

}