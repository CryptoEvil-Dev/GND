#include <gtest/gtest.h>

#include <event/events.hpp>
#include <net/tcp.hpp>

#include "fixtures/event_handlers.hpp"   // если include-путь такой
// или "../fixtures/event_handlers.hpp" — см. CMake

using test_event::AcceptOnceHandler;

TEST(EventCtlUnit, AddDelModSetUnset) {
    event::EventCtl ctl;
    net::TcpListener listener = net::TcpListener::bind(net::SocketAddr("127.0.0.1:0"));
    ASSERT_TRUE(listener.set_nonblocking(true));

    AcceptOnceHandler handler(listener);

    EXPECT_NO_THROW(ctl.add(listener.descriptor(), EPOLLIN, handler));
    EXPECT_NO_THROW(ctl.set  (listener.descriptor(), EPOLLOUT));
    EXPECT_NO_THROW(ctl.unset(listener.descriptor(), EPOLLOUT));
    EXPECT_NO_THROW(ctl.mod  (listener.descriptor(), EPOLLIN));
    EXPECT_NO_THROW(ctl.del  (listener.descriptor()));
    EXPECT_THROW  (ctl.del  (listener.descriptor()), std::runtime_error);
}

TEST(EventCtlUnit, AddOutOfRangeFd) {
    event::EventCtl ctl;
    AcceptOnceHandler* dummy = nullptr;
    (void)dummy;
    // fd = -1 — должно бросить out_of_range
    // нужен валидный handler — берём listener
    net::TcpListener listener = net::TcpListener::bind(net::SocketAddr("127.0.0.1:0"));
    AcceptOnceHandler handler(listener);
    EXPECT_THROW(ctl.add(-1, EPOLLIN, handler), std::out_of_range);
}

TEST(EventCtlUnit, ModOnNonAddedFdThrows) {
    event::EventCtl ctl;
    net::TcpListener listener = net::TcpListener::bind(net::SocketAddr("127.0.0.1:0"));
    AcceptOnceHandler handler(listener);
    // Не добавляли — mod должен бросить
    EXPECT_THROW(ctl.mod(listener.descriptor(), EPOLLIN), std::runtime_error);
}