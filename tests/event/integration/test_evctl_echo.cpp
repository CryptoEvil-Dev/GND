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

#include <event/events.hpp>
#include <net/tcp.hpp>

#include "fixtures/event_handlers.hpp"

using namespace std::chrono_literals;
using test_event::LoopThread;
using test_event::ListenerHandler;
using test_event::wait_until;

TEST(EventCtlIntegration, EchoRoundTrip) {
    event::EventCtl ctl;

    net::TcpListener listener = net::TcpListener::bind(net::SocketAddr("127.0.0.1:0"));
    ASSERT_TRUE(listener.set_nonblocking(true));
    const auto bound = listener.address();

    ListenerHandler lh(listener);
    EXPECT_NO_THROW(ctl.add(lh.fd(), EPOLLIN, lh));

    LoopThread loop(ctl);

    net::TcpStream client = net::TcpStream::connect(bound);
    ASSERT_TRUE(client.set_nonblocking(true));

    const std::string msg = "hello";
    {
        auto w = client.write(std::span<char>(
            const_cast<char*>(msg.data()), msg.size()));
        ASSERT_TRUE(w.ok() || w.would_block());
    }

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
}


TEST(EventCtlIntegration, EchoWhileStop) {
    event::EventCtl ctl;

    net::TcpListener listener = net::TcpListener::bind(net::SocketAddr("127.0.0.1:0"));
    listener.set_nonblocking(true);
    const net::SocketAddr bound = listener.address();

    test_event::SimpleListener lh(listener);
    ctl.add(lh.fd(), EPOLLIN, lh);

    std::jthread _th([&]() {
        std::this_thread::sleep_for(std::chrono::microseconds(10));

        net::TcpStream client = net::TcpStream::connect(bound);
        client.set_nonblocking(true);

        {
            const std::string msg = "hello world";
            size_t written = 0;
            const bool sent = wait_until([&] {
                auto result = client.write(std::span<char>(
                    const_cast<char*>(msg.data() + written), msg.size() - written));
                if(result.ok()) written += result.bytes;
                return written == msg.size();
            });
            if(!sent) {
                ADD_FAILURE() << "failed to send echo request";
                ctl.stop();
                return;
            }

            std::string echo;
            echo.resize(1400);
            net::IoResult res;
            const bool received = wait_until([&] {
                res = client.read(std::span<char>(echo.data(), echo.size()));
                if(res.ok()) {
                    echo.resize(res.bytes);
                    return true;
                }
                return res.closed() || res.error();
            });
            if(!received || !res.ok()) {
                ADD_FAILURE() << "failed to receive echo";
                ctl.stop();
                return;
            }

            EXPECT_EQ(msg, echo);
            
        }

        {
            const std::string msg = "STOPLEASE";
            size_t written = 0;
            const bool sent = wait_until([&] {
                auto result = client.write(std::span<char>(
                    const_cast<char*>(msg.data() + written), msg.size() - written));
                if(result.ok()) written += result.bytes;
                return written == msg.size();
            });
            if(!sent) {
                ADD_FAILURE() << "failed to send stop command";
                ctl.stop();
            }
        }
    });
    ctl.run();
    ctl.del(listener.descriptor());
}