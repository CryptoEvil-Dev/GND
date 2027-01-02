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

#include <iostream>
#include <net/tcp.hpp>
#include <liburing.h>

#include <cerrno>
#include <cstring>

int main([[__attribute_maybe_unused__]] int argc, [[__attribute_maybe_unused__]] char **argv) {

    net::TcpListener listener = net::TcpListener::bind("127.0.0.1:8089");
    listener.set_nonblocking(true);

    struct io_uring ring;
    if(io_uring_queue_init(2048, &ring, 0) != 0) {
        int err = errno;
        throw std::runtime_error(std::format("[ERR] io_uring_queue_init(): ", strerror(err), " [code: ", err, "]"));
    }

    struct io_uring_sqe *sqe = io_uring_get_sqe(&ring);

    net::SocketAddr sa;
    int fd = -1;
    {
        struct sockaddr_in _sa;
        socklen_t _sl = sizeof(_sa);
        io_uring_prep_accept(sqe, listener.descriptor(), reinterpret_cast<sockaddr*>(&_sa), &_sl, SOCK_NONBLOCK | SOCK_CLOEXEC);
        io_uring_sqe_set_data(sqe, &listener);
        io_uring_submit(&ring);

        struct io_uring_cqe* cqe = nullptr;
        io_uring_wait_cqe(&ring, &cqe);
        if(cqe->res >= 0) {
            fd = cqe->res;
        }
        io_uring_cqe_seen(&ring, cqe);
        sa = net::SocketAddr(_sa);
    }
    net::TcpStream client = net::TcpStream(sa, fd);

    

    return 0;
}