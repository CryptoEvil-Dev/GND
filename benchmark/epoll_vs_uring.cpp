#include <net/tcp.hpp>
#include <event/events.hpp>
#include <liburing.h>
#include <memory>
#include <vector>
#include <string>

class StreamHandler : public event::IEventHandler {
public:
    explicit StreamHandler(net::TcpStream s) : _stream(std::move(s)) {
        this->buffer.resize(1400);
    };
    void on_read(event::EventCtl& ctl) override {
        if(this->buffer.empty()) {
            net::IoResult res = this->_stream.read(buffer);
            while(res.would_block()) {
                res = this->_stream.read(buffer);
            }
            if(res.ok()) {
                ctl.mod(this->_stream.descriptor(), EPOLLOUT);
            } else {
                ctl.del(this->_stream.descriptor());
                this->_stream.close();
            }
        } else {
            ctl.mod(this->_stream.descriptor(), EPOLLOUT);
        }
    };
    void on_write(event::EventCtl& ctl) override {
        if(this->buffer.empty()) {
            ctl.mod(this->_stream.descriptor(), EPOLLIN);
        } else {
            net::IoResult res = this->_stream.write(buffer);
            while(res.would_block()) {
                res = this->_stream.write(buffer);
            }
            if(res.ok()) {
                buffer.clear();
                buffer.resize(1400);
                ctl.mod(this->_stream.descriptor(), EPOLLIN);
            } else {
                ctl.del(this->_stream.descriptor());
                this->_stream.close();
            }
        }
    };
    void on_hup(event::EventCtl& ctl) override {
        ctl.del(this->_stream.descriptor());
        this->_stream.close();
    };
    void on_err(event::EventCtl& ctl) override {
        ctl.del(this->_stream.descriptor());
        this->_stream.close();
    };
    int fd() const override {
        return this->_stream.descriptor();
    }
private:
    net::TcpStream _stream;
    std::string buffer;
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

int epoll_main(int argc, char **argv) {
    net::TcpListener listener = net::TcpListener::bind("127.0.0.1:0");
    listener.set_nonblocking(true);

    event::EventCtl ectl = event::EventCtl();
    AcceptHandler clbk = AcceptHandler(listener);
    ectl.add(listener.descriptor(), EPOLLIN, clbk);
    ectl.run();

    return 0;
}


int uring_main(int argc, char **argv) {

    return 0;
}


int main(int argc, char **argv) {

    return 0;
}