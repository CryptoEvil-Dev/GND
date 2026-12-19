#include <net/tcp.hpp>
#include <event/events.hpp>
#include <liburing.h>
#include <memory>

class StreamHandler : public event::IEventHandler {
public:
    StreamHandler(event::EventCtl& ectl, net::TcpStream s) : _stream(std::move(s)), _ectl(ectl) {};
    void on_read(event::EventCtl& ctl) override;
    void on_write(event::EventCtl& ctl) override;
    void on_hup(event::EventCtl& ctl) override;
    void on_err(event::EventCtl& ctl) override;
    int fd() const override {
        return this->_stream.descriptor();
    }
private:
    net::TcpStream _stream;
    event::EventCtl& _ectl;
};

class AcceptHandler : public event::IEventHandler {
public:
    AcceptHandler(event::EventCtl& ectl, net::TcpListener& l) : _listener(l), _ectl(ectl) {};
    void on_read(event::EventCtl& ctl) override;
    void on_write(event::EventCtl& ctl) override;
    void on_hup(event::EventCtl& ctl) override;
    void on_err(event::EventCtl& ctl) override;
    int fd() const override {
        return this->_listener.descriptor();
    }
private:
    net::TcpListener& _listener;
    event::EventCtl& _ectl;
};

int epoll_main(int argc, char **argv) {
    net::TcpListener listener = net::TcpListener::bind("127.0.0.1:0");
    listener.set_nonblocking(true);

    event::EventCtl ectl = event::EventCtl();
    AcceptHandler clbk = AcceptHandler(ectl, listener);
    ectl.add(listener.descriptor(), EPOLLIN, clbk);

    return 0;
}


int uring_main(int argc, char **argv) {

    return 0;
}


int main(int argc, char **argv) {

    return 0;
}