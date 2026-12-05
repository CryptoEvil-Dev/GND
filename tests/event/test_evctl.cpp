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

#include <gtest/gtest.h>

#include <net/tcp.hpp>
#include <event/events.hpp>

#include <atomic>
#include <chrono>
#include <cstring>
#include <memory>
#include <span>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

using namespace std::chrono_literals;

namespace {

// ---------------------------------------------------------------------------
// Полезные хелперы
// ---------------------------------------------------------------------------

// Ждём, пока предикат не станет true, или таймаут.
template <class Pred>
bool wait_until(Pred p, std::chrono::milliseconds timeout = 5s) {
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (std::chrono::steady_clock::now() < deadline) {
        if (p()) return true;
        std::this_thread::sleep_for(1ms);
    }
    return p();
}

// Запускает EventCtl::run() в потоке; stop() + join — в деструкторе.
class LoopThread {
public:
    explicit LoopThread(event::EventCtl& ctl) : ctl_(ctl), th_([this] { ctl_.run(); }) {}
    ~LoopThread() {
        ctl_.stop();
        if (th_.joinable()) th_.join();
    }
private:
    event::EventCtl& ctl_;
    std::thread th_;
};

// ---------------------------------------------------------------------------
// Простой обработчик для юнит-теста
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
        // LT: читаем до would_block, на closed/error — закрываемся.
        for (;;) {
            auto res = _stream.read(std::span<char>(buffer.data(), buffer.size()));
            if (res.ok()) {
                buffer.resize(res.bytes);
                break;   // одно чтение за раз — ок для теста
            }
            if (res.would_block()) break;
            // closed / error
            ev.del(_stream.descriptor());
            _stream.close();
            return;
        }
        // Готовы писать эхо.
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
            if (res.would_block()) return;   // ждём следующий EPOLLOUT
            // closed / error
            ev.del(_stream.descriptor());
            _stream.close();
            return;
        }
        // Всё отписали — закрываемся.
        ev.del(_stream.descriptor());
        _stream.close();
    }

    void on_hup(event::EventCtl& ev) override {
        ev.del(_stream.descriptor());
        _stream.close();
    }
    void on_err(event::EventCtl& ev) override {
        ev.del(_stream.descriptor());
        _stream.close();
    }

    int fd() const override { return _stream.descriptor(); }

private:
    net::TcpStream _stream;
    std::string buffer;
};

// ---------------------------------------------------------------------------
// ListenerHandler: принимает соединения.
// ---------------------------------------------------------------------------
class ListenerHandler final : public event::IEventHandler {
public:
    explicit ListenerHandler(net::TcpListener& l) : _listener(l) {}

    void on_read(event::EventCtl& ev) override {
        try {
            net::TcpStream stream = _listener.accept();
            stream.set_nonblocking(true);           // важно!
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

} // namespace

// ---------------------------------------------------------------------------
// Юнит-тест: add / del / mod / set / unset. Без run().
// ---------------------------------------------------------------------------
TEST(TestEventCtl, AddDelModSetUnset) {
    event::EventCtl evctl;
    net::TcpListener listener = net::TcpListener::bind(net::SocketAddr("127.0.0.1:0"));
    ASSERT_TRUE(listener.set_nonblocking(true));

    AcceptOnceHandler handler(listener);

    EXPECT_NO_THROW(evctl.add(listener.descriptor(), EPOLLIN, handler));
    EXPECT_NO_THROW(evctl.set  (listener.descriptor(), EPOLLOUT));
    EXPECT_NO_THROW(evctl.unset(listener.descriptor(), EPOLLOUT));
    EXPECT_NO_THROW(evctl.mod  (listener.descriptor(), EPOLLIN));
    EXPECT_NO_THROW(evctl.del  (listener.descriptor()));
    EXPECT_THROW  (evctl.del  (listener.descriptor()), std::runtime_error);
}

// ---------------------------------------------------------------------------
// Интеграционный: сервер принимает, эхо, клиент читает, loop останавливается.
// ---------------------------------------------------------------------------
TEST(TestEventCtl, EchoRoundTrip) {
    event::EventCtl ctl;

    net::TcpListener listener = net::TcpListener::bind(net::SocketAddr("127.0.0.1:0"));
    ASSERT_TRUE(listener.set_nonblocking(true));
    const auto bound = listener.address();

    ListenerHandler lh(listener);
    EXPECT_NO_THROW(ctl.add(lh.fd(), EPOLLIN, lh));

    // Запускаем loop в фоне.
    LoopThread loop(ctl);

    // Клиент.
    net::TcpStream client = net::TcpStream::connect(bound);
    ASSERT_TRUE(client.set_nonblocking(true));

    // Отправляем "hello".
    const std::string msg = "hello";
    {
        auto w = client.write(std::span<char>(
            const_cast<char*>(msg.data()), msg.size()));
        // nonblocking write может частично — для 5 байт обычно всё сразу.
        ASSERT_TRUE(w.ok() || w.would_block());
    }

    // Читаем эхо.
    std::string echo;
    echo.reserve(msg.size());
    char buf[64];
    ASSERT_TRUE(wait_until([&] {
        auto r = client.read(std::span<char>(buf, sizeof(buf)));
        if (r.ok()) { echo.append(buf, r.bytes); return echo.size() >= msg.size(); }
        if (r.would_block() || r.closed()) return false;
        return true;
    }, 5s)) << "timeout waiting for echo";

    EXPECT_EQ(echo, msg);

    // Останавливаем loop (LoopThread::~LoopThread).
}