// Server networking: TCP connections and the fixed 60 Hz loop, all on one asio thread.
#include <chrono>
#include <cstdio>

#include "net/server.hpp"

namespace ls::net {

using asio::ip::tcp;

class Connection : public Link, public std::enable_shared_from_this<Connection> {
public:
    Connection(Server& srv, tcp::socket sock) : srv_(srv), sock_(std::move(sock)), timer_(sock_.get_executor()) {}

    void start() {
        std::error_code ec;
        sock_.set_option(tcp::no_delay(true), ec);
        timer_.expires_after(std::chrono::seconds(10));  // the hello must arrive in time
        auto self = shared_from_this();
        timer_.async_wait([self](const std::error_code& e) {
            if (!e && !self->client_) self->close();
        });
        read();
    }

    void write(const std::string& data) override {
        if (closed_) return;
        bool idle = out_.empty();
        out_.push_back(data);
        bytes_ += data.size();
        if (idle) flush();
    }

    void close() override {
        if (closed_) return;
        closed_ = true;
        std::error_code ec;
        sock_.shutdown(tcp::socket::shutdown_both, ec);
        sock_.close(ec);
        timer_.cancel();
    }

    size_t buffered() const override { return bytes_; }

private:
    Server& srv_;
    tcp::socket sock_;
    asio::steady_timer timer_;
    asio::streambuf buf_{MAX_LINE};
    std::deque<std::string> out_;
    size_t bytes_ = 0;
    bool closed_ = false;
    Client* client_ = nullptr;

    void flush() {
        auto self = shared_from_this();
        asio::async_write(sock_, asio::buffer(out_.front()), [self](const std::error_code& e, size_t) {
            if (e) return self->finish();
            self->bytes_ -= self->out_.front().size();
            self->out_.pop_front();
            if (!self->out_.empty() && !self->closed_) self->flush();
        });
    }

    void read() {
        auto self = shared_from_this();
        asio::async_read_until(sock_, buf_, '\n', [self](const std::error_code& e, size_t n) {
            if (e) return self->finish();
            std::string line(asio::buffers_begin(self->buf_.data()), asio::buffers_begin(self->buf_.data()) + n);
            self->buf_.consume(n);
            if (!self->on_line(line)) return self->finish();
            self->read();
        });
    }

    bool on_line(const std::string& line) {
        json msg;
        try {
            msg = decode(line);
        } catch (const std::exception&) {
            return false;
        }
        bool well_formed = msg.is_object() && msg.contains("t") && msg["t"].is_string();
        if (client_) {
            try {
                if (well_formed) srv_.on_message(client_, msg);
            } catch (const json::exception&) {  // malformed fields: ignore the message
            }
            return true;
        }
        if (!well_formed || msg["t"] != "hello" || !msg.contains("v") || msg["v"] != VERSION) {
            write(encode({{"t", "error"}, {"msg", "protocol mismatch (server speaks v" + std::to_string(VERSION) + ")"}}));
            closing_after_write();
            return true;
        }
        try {
            std::string name = msg.contains("name") && msg["name"].is_string() ? msg["name"].get<std::string>() : "";
            client_ = srv_.join(name, shared_from_this());
        } catch (const std::invalid_argument& e) {
            write(encode({{"t", "error"}, {"msg", e.what()}}));
            closing_after_write();
            return true;
        }
        std::printf("+ %s joined (%zu connected)\n", client_->name.c_str(), srv_.clients.size());
        std::fflush(stdout);
        return true;
    }

    // Let the error message reach the client, then hang up.
    void closing_after_write() {
        auto self = shared_from_this();
        timer_.expires_after(std::chrono::milliseconds(200));
        timer_.async_wait([self](const std::error_code&) { self->finish(); });
    }

    void finish() {
        if (client_) {
            std::string name = client_->name;
            srv_.leave(client_);
            client_ = nullptr;
            std::printf("- %s left (%zu connected)\n", name.c_str(), srv_.clients.size());
            std::fflush(stdout);
        }
        close();
    }
};

static void accept_loop(Server& srv, tcp::acceptor& acc) {
    acc.async_accept([&srv, &acc](const std::error_code& e, tcp::socket sock) {
        if (e) return;
        std::make_shared<Connection>(srv, std::move(sock))->start();
        accept_loop(srv, acc);
    });
}

void Server::serve(const std::string& host, int port_) {
    io_.restart();
    tcp::endpoint ep(asio::ip::make_address(host), asio::ip::port_type(port_));
    tcp::acceptor acc(io_);
    acc.open(ep.protocol());
    acc.set_option(tcp::acceptor::reuse_address(true));
    acc.bind(ep);
    acc.listen();
    port = acc.local_endpoint().port();
    std::printf("Lightspeed Racing server on %s:%d: c = %g u/s, %d laps per round\n", host.c_str(), port.load(),
                world->cfg->c, race->laps);
    std::vector<std::string> ips;  // addresses other machines can reach this listener on
    if (ep.address().is_unspecified())
        ips = lan_addresses();
    else if (!ep.address().is_loopback())
        ips = {ep.address().to_string()};
    if (ips.empty())
        std::printf("No network address: only this machine can join (127.0.0.1:%d)\n", port.load());
    else
        std::printf("Room code: %s  (players on this network can also join with  lightspeed --join %s:%d)\n",
                    room_code(ips[0], port.load()).c_str(), ips[0].c_str(), port.load());
    std::fflush(stdout);
    accept_loop(*this, acc);
    // Fixed 60 Hz steps, caught up if a wake-up ran late; skip ahead after a stall.
    using clock = std::chrono::steady_clock;
    auto step = std::chrono::duration_cast<clock::duration>(std::chrono::duration<double>(TICK));
    asio::steady_timer timer(io_);
    auto next = clock::now();
    std::function<void()> loop = [&] {
        auto now = clock::now();
        if (now - next > std::chrono::milliseconds(250)) next = now;
        while (next <= now) {
            tick();
            next += step;
        }
        timer.expires_at(next);
        timer.async_wait([&](const std::error_code& e) {
            if (!e) loop();
        });
    };
    loop();
    io_.run();
}

void Server::stop() { io_.stop(); }

}  // namespace ls::net
