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
#include <liburing.h>
#include <poll.h> // только для флагов POLLIN и POLLOUT
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <span>
#include <system_error>
#include <utility>

#include "net/tcp.hpp"

constexpr size_t CHUNK_SIZE   = 1400;
constexpr size_t META_RESERVE = 64;

enum class State : uint8_t { Read, Write };

struct Conn {
    net::TcpStream stream;
    State          state   = State::Read;
    bool           stamped = false;
    size_t         len     = 0;
    size_t         sent    = 0;
    char           buf[CHUNK_SIZE + META_RESERVE]{};
};

int64_t now_us() {
    auto now = std::chrono::system_clock::now().time_since_epoch();
    return std::chrono::duration_cast<std::chrono::microseconds>(now).count();
}

void poll_fd(io_uring* ring, int fd, short mask, void* tag) {
    io_uring_sqe* sqe = io_uring_get_sqe(ring);
    io_uring_prep_poll_add(sqe, fd, mask);
    io_uring_sqe_set_data(sqe, tag);
}

int main(int argc, char **argv) {
    net::SocketAddr addr;
    if(argc != 2) {
        std::cerr << "Usage: io_uring_bench <IP:PORT>" << std::endl;
        return 1;
    } else {
        try {
            addr = net::SocketAddr(argv[1]);
        } catch(const std::exception& e) {
            std::cerr << "Invalid address: " << e.what() << std::endl;
            return 1;
        }
    }

    net::TcpListener listener = net::TcpListener::bind(addr);
    listener.set_nonblocking(true);

    io_uring ring;
    io_uring_queue_init(256, &ring, 0);

    poll_fd(&ring, listener.descriptor(), POLLIN, nullptr);

    while (true) {
        io_uring_submit_and_wait(&ring, 1);

        io_uring_cqe* cqe;
        unsigned head;
        unsigned count = 0;

        io_uring_for_each_cqe(&ring, head, cqe) {
            ++count;
            void* tag = io_uring_cqe_get_data(cqe);

            if (tag == nullptr) {
                while (true) {
                    try {
                        net::TcpStream client = listener.accept();
                        client.set_nonblocking(true);
                        auto* conn = new Conn{std::move(client), State::Read};
                        poll_fd(&ring, conn->stream.descriptor(), POLLIN, conn);
                    } catch (const std::system_error& e) {
                        if (e.code() == std::errc::resource_unavailable_try_again ||
                            e.code() == std::errc::operation_would_block) {
                            break;
                        }
                        throw;
                    }
                }
                poll_fd(&ring, listener.descriptor(), POLLIN, nullptr);
                continue;
            }

            auto* conn = static_cast<Conn*>(tag);

            if (conn->state == State::Read) {
                net::IoResult res = conn->stream.read(std::span<char>(conn->buf, CHUNK_SIZE));

                if (res.ok()) {
                    auto time_ms = now_us();
                    int written = std::snprintf(
                        conn->buf + res.bytes,
                        META_RESERVE,
                        "\nRECIEVED: %lld\n",
                        static_cast<long long>(time_ms)
                    );

                    conn->len     = res.bytes + static_cast<size_t>(written);
                    conn->sent    = 0;
                    conn->stamped = false;
                    conn->state   = State::Write;
                    poll_fd(&ring, conn->stream.descriptor(), POLLOUT, conn);
                }
                else if (res.would_block()) {
                    poll_fd(&ring, conn->stream.descriptor(), POLLIN, conn);
                }
                else {
                    delete conn;
                }
            }
            else if (conn->state == State::Write) {
                if (!conn->stamped) {
                    auto time_ms = now_us();
                    int written = std::snprintf(
                        conn->buf + conn->len,
                        sizeof(conn->buf) - conn->len,
                        "SENDED: %lld\n",
                        static_cast<long long>(time_ms)
                    );
                    conn->len += static_cast<size_t>(written);
                    conn->stamped = true;
                }

                std::span<char> to_send(conn->buf + conn->sent, conn->len - conn->sent);
                net::IoResult res = conn->stream.write(to_send);

                if (res.ok()) {
                    conn->sent += res.bytes;
                    if (conn->sent < conn->len) {
                        poll_fd(&ring, conn->stream.descriptor(), POLLOUT, conn);
                    } else {
                        conn->state = State::Read;
                        poll_fd(&ring, conn->stream.descriptor(), POLLIN, conn);
                    }
                }
                else if (res.would_block()) {
                    poll_fd(&ring, conn->stream.descriptor(), POLLOUT, conn);
                }
                else {
                    delete conn;
                }
            }
        }
        io_uring_cq_advance(&ring, count);
    }

    io_uring_queue_exit(&ring);
    return 0;
}
