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
#include <net/tcp.hpp>

#include <atomic>
#include <chrono>
#include <memory>
#include <span>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

namespace test_event {

// ---------------------------------------------------------------------------
// wait_until: ждём предикат до таймаута (не флакаем на sleep_for).
// ---------------------------------------------------------------------------
template <class Pred>
bool wait_until(Pred p, std::chrono::milliseconds timeout = std::chrono::seconds(5)) {
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (std::chrono::steady_clock::now() < deadline) {
        if (p()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return p();
}

// ---------------------------------------------------------------------------
// LoopThread: RAII над EventCtl::run() + stop().
// ---------------------------------------------------------------------------
class LoopThread {
public:
    explicit LoopThread(event::EventCtl& ctl)
        : ctl_(ctl), th_([this] { ctl_.run(); }) {}
    ~LoopThread() {
        ctl_.stop();
        if (th_.joinable()) th_.join();
    }
    LoopThread(const LoopThread&) = delete;
    LoopThread& operator=(const LoopThread&) = delete;
private:
    event::EventCtl& ctl_;
    std::thread th_;
};

// ---------------------------------------------------------------------------
// AcceptOnceHandler: принимает одно соединение и закрывает его.
// ---------------------------------------------------------------------------
class AcceptOnceHandler final : public event::IEventHandler {
public:
    explicit AcceptOnceHandler(net::TcpListener& l) : listener_(l) {}

    void on_read(event::EventCtl&) override {
        try {
            net::TcpStream stream = listener_.accept();
            stream.close();
            ++accepted_;
        } catch (const std::system_error& e) {
            const int v = e.code().value();
            if (v != EAGAIN && v != EWOULDBLOCK) throw;
        }
    }
    void on_write(event::EventCtl&) override {}
    void on_hup  (event::EventCtl&) override {}
    void on_err  (event::EventCtl&) override {}

    int fd() const override { return listener_.descriptor(); }
    int accepted() const { return accepted_; }

private:
    net::TcpListener& listener_;
    int accepted_ = 0;
};

// ---------------------------------------------------------------------------
// StreamHandler: одно соединение, эхо.
// ---------------------------------------------------------------------------
class StreamHandler final : public event::IEventHandler {
public:
    explicit StreamHandler(net::TcpStream s) : _stream(std::move(s)) {
        buffer.resize(1400);
    }

    void on_read(event::EventCtl& ev) override {
        for (;;) {
            auto res = _stream.read(std::span<char>(buffer.data(), buffer.size()));
            if (res.ok()) { buffer.resize(res.bytes); break; }
            if (res.would_block()) break;
            ev.del(_stream.descriptor());
            _stream.close();
            return;
        }
        ev.mod(_stream.descriptor(), EPOLLOUT);
    }

    void on_write(event::EventCtl& ev) override {
        while (!buffer.empty()) {
            auto res = _stream.write(std::span<char>(buffer.data(), buffer.size()));
            if (res.ok()) {
                if (res.bytes < buffer.size()) buffer.erase(0, res.bytes);
                else                            buffer.clear();
                continue;
            }
            if (res.would_block()) return;
            ev.del(_stream.descriptor());
            _stream.close();
            return;
        }
        ev.del(_stream.descriptor());
        _stream.close();
    }

    void on_hup(event::EventCtl& ev) override { ev.del(_stream.descriptor()); _stream.close(); }
    void on_err(event::EventCtl& ev) override { ev.del(_stream.descriptor()); _stream.close(); }

    int fd() const override { return _stream.descriptor(); }

private:
    net::TcpStream _stream;
    std::string buffer;
};

// ---------------------------------------------------------------------------
// ListenerHandler: принимает соединения, создаёт StreamHandler на каждое.
// ---------------------------------------------------------------------------
class ListenerHandler final : public event::IEventHandler {
public:
    explicit ListenerHandler(net::TcpListener& l) : _listener(l) {}

    void on_read(event::EventCtl& ev) override {
        try {
            net::TcpStream stream = _listener.accept();
            stream.set_nonblocking(true);
            _handlers.push_back(std::make_unique<StreamHandler>(std::move(stream)));
            ev.add(_handlers.back()->fd(), EPOLLIN, *_handlers.back());
        } catch (const std::system_error& e) {
            const int v = e.code().value();
            if (v == EAGAIN || v == EWOULDBLOCK) return;
            throw;
        }
    }
    void on_write(event::EventCtl&) override {}
    void on_hup  (event::EventCtl&) override {}
    void on_err  (event::EventCtl&) override {}

    int fd() const override { return _listener.descriptor(); }

private:
    net::TcpListener& _listener;
    std::vector<std::unique_ptr<StreamHandler>> _handlers;
};





class SimpleStream final : public event::IEventHandler {
public:
    explicit SimpleStream(net::TcpStream s) : _stream(std::move(s)) {}

    void on_read(event::EventCtl& ev) override {
        buffer.resize(1400);
        for(;;) {
            net::IoResult res = _stream.read(std::span<char>(buffer.data(), buffer.size()));
            if(res.would_block()) return;

            if(res.ok()) {
                buffer.resize(res.bytes);

                if(buffer == "STOPLEASE\0") {
                    ev.del(_stream.descriptor());
                    _stream.close();
                    ev.stop();
                    return;
                }

                ev.mod(_stream.descriptor(), EPOLLOUT);
            } else {
                ev.del(_stream.descriptor());
                _stream.close();
            }
            break;
        }
        return;
    }

    void on_write(event::EventCtl& ev) override {
        if(buffer.empty()) {
            ev.mod(_stream.descriptor(), EPOLLIN);
            return;
        }

        for(;;) {
            net::IoResult res = _stream.write(std::span<char>(buffer.data(), buffer.size()));
            if(res.would_block()) return;

            if(res.ok()) {
                if(res.bytes < buffer.size()) {
                    buffer.erase(0, res.bytes);
                    return;
                }
                buffer.clear();
                ev.mod(_stream.descriptor(), EPOLLIN);
            } else {
                ev.del(_stream.descriptor());
                _stream.close();
            }
            break;
        }
        return;
    }

    void on_hup(event::EventCtl&) override {}
    void on_err(event::EventCtl&) override {}


    int fd() const override { return _stream.descriptor(); }


private:
    net::TcpStream _stream;
    std::string buffer;
};


class SimpleListener final : public event::IEventHandler {
public:
    explicit SimpleListener(net::TcpListener& l) : _listener(l) {}

    void on_read(event::EventCtl& ev) override {
        try {
            net::TcpStream stream = _listener.accept();
            stream.set_nonblocking(true);
            _handlers.push_back(std::make_unique<SimpleStream>(std::move(stream)));

            ev.add(_handlers.back()->fd(), EPOLLIN, *_handlers.back());
        } catch(std::system_error& e) {
            const int v = e.code().value();
            if(v == EAGAIN || v == EWOULDBLOCK) return;
            throw;
        }
    }

    void on_write(event::EventCtl&) override {}
    void on_hup(event::EventCtl&) override {}
    void on_err(event::EventCtl&) override {}

    int fd() const override { return _listener.descriptor(); }

private:
    net::TcpListener& _listener;
    std::vector<std::unique_ptr<SimpleStream>> _handlers;
};


} // namespace test_event