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
#include <event/events.hpp>
#include <string>
#include <vector>
#include <memory>

#include <chrono>

// TODO: Add a monotonically increasing timestamp's for fixed (packet recieved, packet sent).

class StreamHandler : public event::IEventHandler {
public:
    explicit StreamHandler(net::TcpStream s) : _stream(std::move(s)) {};
    void on_read(event::EventCtl& ctl) override {
        if(this->buffer.empty()) {
            auto time_now = std::chrono::system_clock::now();
            auto time_ms = std::chrono::duration_cast<std::chrono::microseconds>(time_now.time_since_epoch()).count();
            
            this->buffer.resize(1400);
            net::IoResult res = this->_stream.read(buffer);
            if(res.would_block()) {
                this->buffer.clear();
                return;
            }
            if(res.ok()) {
                this->buffer.resize(res.bytes);
                if(buffer == "STOPLEASE\n") {
                    close_connection(ctl);
                    ctl.stop();
                    return;
                }

                this->buffer.append("\nRECIEVED: " + std::to_string(time_ms));

                ctl.mod(this->_stream.descriptor(), EPOLLOUT);
            } else if(res.closed()) {
                this->buffer.clear();
                this->eof_received = true;
                ctl.mod(this->_stream.descriptor(), EPOLLOUT);
            } else {
                close_connection(ctl);
            }
        } else {
            ctl.mod(this->_stream.descriptor(), EPOLLOUT);
        }
    };
    void on_write(event::EventCtl& ctl) override {
        if(this->buffer.empty()) {
            if(this->eof_received) {
                close_connection(ctl);
                return;
            }
            ctl.mod(this->_stream.descriptor(), EPOLLIN);
        } else {
            while(!this->buffer.empty()) {
                auto time_now = std::chrono::system_clock::now();
                auto time_ms = std::chrono::duration_cast<std::chrono::microseconds>(time_now.time_since_epoch()).count();
                this->buffer.append("\nSENDED: " + std::to_string(time_ms) + "\n");

                net::IoResult res = this->_stream.write(buffer);
                if(res.would_block()) return;
                if(!res.ok()) {
                    close_connection(ctl);
                    return;
                }
                this->buffer.erase(0, res.bytes);
            }

            if(this->eof_received) close_connection(ctl);
            else ctl.mod(this->_stream.descriptor(), EPOLLIN);
        }
    };
    void on_hup(event::EventCtl& ctl) override {
        close_connection(ctl);
    };
    void on_err(event::EventCtl& ctl) override {
        close_connection(ctl);
    };
    int fd() const override {
        return this->_stream.descriptor();
    }
private:
    void close_connection(event::EventCtl& ctl) {
        const int socket_fd = this->_stream.descriptor();
        if(socket_fd < 0) return;
        ctl.del(socket_fd);
        this->_stream.close();
    }

    net::TcpStream _stream;
    std::string buffer;
    bool eof_received = false;
};

class AcceptHandler : public event::IEventHandler {
public:
    AcceptHandler(net::TcpListener& l) : _listener(l) {};
    void on_read(event::EventCtl& ctl) override {
        net::TcpStream stream = this->_listener.accept();
        stream.set_nonblocking(true);

        std::unique_ptr<StreamHandler> handler = std::make_unique<StreamHandler>(std::move(stream));
        const int fd = handler->fd();
        this->_streams.push_back(std::move(handler));
        ctl.add(fd, EPOLLIN, *this->_streams.back());
    };
    void on_write(event::EventCtl& ctl) override {};
    void on_hup(event::EventCtl& ctl) override {};
    void on_err(event::EventCtl& ctl) override {};
    int fd() const override {
        return this->_listener.descriptor();
    }
private:
    net::TcpListener& _listener;
    std::vector<std::unique_ptr<StreamHandler>> _streams;
};

int main(int argc, char **argv) {
    net::SocketAddr addr;
    if(argc != 2) {
        std::cerr << "Usage: epoll_bench <IP:PORT>" << std::endl;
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

    event::EventCtl ectl = event::EventCtl();
    AcceptHandler clbk = AcceptHandler(listener);
    ectl.add(listener.descriptor(), EPOLLIN, clbk);

    std::cout << "Listening on " << listener.address() << std::endl;

    ectl.run();

    return 0;
}
