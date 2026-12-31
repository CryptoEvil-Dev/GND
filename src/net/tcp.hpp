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
#include <net/addrs.hpp>
#include <span>

namespace net {


enum class IoStatus : uint8_t {
    Data,
    WouldBlock,
    Closed,
    Error,
};

struct IoResult {
    size_t   bytes  = 0;
    int      serr   = 0;
    IoStatus result = IoStatus::Data;

    constexpr bool ok() const noexcept { return result == IoStatus::Data; }
    constexpr bool would_block() const noexcept { return result == IoStatus::WouldBlock; }
    constexpr bool closed() const noexcept { return result == IoStatus::Closed; }
    constexpr bool error() const noexcept { return result == IoStatus::Error; }
};



class TcpStream {
public:
    TcpStream(const TcpStream&) = delete;
    TcpStream(TcpStream&& other) noexcept;
    TcpStream(const SocketAddr& raw_addr, const int fd) : peer(raw_addr), fd(fd) {};

    ~TcpStream();

    TcpStream& operator = (const TcpStream&) = delete;
    TcpStream& operator = (TcpStream&&) noexcept;

    static TcpStream connect(const net::SocketAddr& conn);
    static TcpStream connect_nonblocking(const net::SocketAddr& conn);

    [[nodiscard]] SocketAddr peer_addr() const noexcept;

    IoResult read(std::span<char> buffer) noexcept;
    IoResult write(const std::span<char> buffer) noexcept;

    bool set_nonblocking(bool flag);
    [[nodiscard]] int descriptor() const noexcept;

    void close() noexcept;

    friend class TcpListener;
private:
    TcpStream(int _fd, SocketAddr _addr) : fd(_fd), peer(_addr) {};
    int fd;
    SocketAddr peer;
};


class TcpListener {
public:
    TcpListener(const TcpListener&) = delete;
    TcpListener(TcpListener&& other) noexcept;

    ~TcpListener();

    TcpListener& operator = (const TcpListener&) = delete;
    TcpListener& operator = (TcpListener&&) noexcept;

    [[nodiscard]] TcpStream accept();
    [[nodiscard]] static TcpListener bind(const SocketAddr& addr);

    bool set_nonblocking(bool flag);
    [[nodiscard]] int descriptor() const noexcept;
    [[nodiscard]] SocketAddr address() const noexcept;
    void close() noexcept;

private:
    TcpListener(SocketAddr _addr, int _fd) : fd(_fd), addr(_addr) {};
    int fd;
    SocketAddr addr;
};


static_assert(sizeof(IoStatus) <= 16, "IoStatus must fit in two register to avoid sret");


}