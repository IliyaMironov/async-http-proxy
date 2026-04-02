#include "headers.h"

#include <boost/asio.hpp>
#include <boost/asio/io_service.hpp>
#include <boost/asio/co_spawn.hpp>
#include <boost/asio/detached.hpp>
#include <boost/asio/read_until.hpp>
#include <boost/asio/use_awaitable.hpp>

#include <format>
#include <print>
#include <string_view>
#include <iostream>

using boost::asio::io_service;
using boost::asio::co_spawn;
using boost::asio::async_read_until;
using boost::asio::awaitable;
using boost::asio::use_awaitable;
using boost::system::error_code;
using boost::asio::buffer;
using boost::asio::dynamic_buffer;
using boost::asio::transfer_at_least;
using boost::asio::ip::tcp;


constexpr std::string_view delimiter = "\r\n\r\n";


awaitable<void> session(tcp::socket client_socket, io_service& io_service)
{
    try {
        std::string client_buf;
        co_await async_read_until(client_socket, dynamic_buffer(client_buf), delimiter, use_awaitable);

        auto [host, port] = findHost(client_buf);
        if (host.empty()) {
            std::println(stderr, "No Host header found, closing session");
            co_return;
        }

        std::println("{}", std::format("Proxying request to {}:{}", host, port));

        tcp::resolver resolver(io_service);
        auto endpoints = co_await resolver.async_resolve(host, port, use_awaitable);
        tcp::socket server_socket(io_service);
        co_await boost::asio::async_connect(server_socket, endpoints, use_awaitable);

        co_await boost::asio::async_write(server_socket, buffer(client_buf), use_awaitable);

        std::string server_buf;
        size_t headers_end = co_await async_read_until(
            server_socket, dynamic_buffer(server_buf), delimiter, use_awaitable);

        auto content_length = findContentLength(std::string_view(server_buf.data(), headers_end));

        co_await boost::asio::async_write(
            client_socket, buffer(server_buf.data(), headers_end), use_awaitable);

        size_t body_in_buf = server_buf.size() - headers_end;
        if (body_in_buf > 0) {
            co_await boost::asio::async_write(
                client_socket, buffer(server_buf.data() + headers_end, body_in_buf), use_awaitable);
        }

        if (!content_length || *content_length == 0) {
            co_return;
        }

        if (body_in_buf < *content_length) {
            size_t remaining = *content_length - body_in_buf;
            std::string body;
            while (body.size() < remaining) {
                co_await boost::asio::async_read(
                    server_socket, dynamic_buffer(body, remaining), transfer_at_least(1), use_awaitable);
            }
            co_await boost::asio::async_write(client_socket, buffer(body), use_awaitable);
        }

        server_socket.shutdown(tcp::socket::shutdown_both);
        client_socket.shutdown(tcp::socket::shutdown_both);

    } catch (const std::exception& e) {
        std::println(stderr, "Session error: {}", e.what());
    }
}

class Server
{
public:
    Server(io_service& io_service, short port)
        : io_service_(io_service)
        , acceptor_(io_service, tcp::endpoint(tcp::v4(), port))
        , socket_(io_service)
    {
        on_accept();
    }

private:
    void on_accept()
    {
        acceptor_.async_accept(socket_,
            [this](error_code ec)
            {
                if (!ec) {
                    co_spawn(io_service_,
                             session(std::move(socket_), io_service_),
                             boost::asio::detached);
                    socket_ = tcp::socket(io_service_);
                }
                on_accept();
            });
    }

    io_service& io_service_;
    tcp::acceptor acceptor_;
    tcp::socket socket_;
};

int main(int argc, char* argv[]) {
    try {
        if (argc != 2) {
            std::cerr << "Usage: proxy_server";
            std::cerr << " <listen_port>\n";
            return 1;
        }
        io_service io_service(1);
        Server server(io_service, std::atoi(argv[1]));
        io_service.run();

    } catch (const std::exception& e) {
        std::cerr << "Exception: " << e.what() << std::endl;
    }
}
