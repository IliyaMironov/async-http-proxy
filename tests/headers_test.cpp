#include <gtest/gtest.h>
#include <map>
#include <vector>
#include "headers.h"

TEST(iterHeaders, Empty) {
    int count = 0;
    iterHeaders("", [&](std::string_view, std::string_view) { ++count; });
    EXPECT_EQ(count, 0);
}

TEST(iterHeaders, SkipRequestLine) {
    int count = 0;
    iterHeaders("GET / HTTP/1.1\r\n\r\n", [&](std::string_view, std::string_view) { ++count; });
    EXPECT_EQ(count, 0);
}

TEST(iterHeaders, SingleHeader) {
    std::string name, value;
    iterHeaders("GET / HTTP/1.1\r\nHost: example.com\r\n\r\n",
        [&](std::string_view n, std::string_view v) {
            name = n;
            value = v;
        });
    EXPECT_EQ(name, "Host");
    EXPECT_EQ(value, "example.com");
}

TEST(iterHeaders, MultipleHeaders) {
    std::map<std::string, std::string> headers;
    iterHeaders("GET / HTTP/1.1\r\nHost: example.com\r\nContent-Length: 42\r\n\r\n",
        [&](std::string_view n, std::string_view v) {
            headers[std::string(n)] = std::string(v);
        });
    ASSERT_EQ(headers.size(), 2u);
    EXPECT_EQ(headers["Host"], "example.com");
    EXPECT_EQ(headers["Content-Length"], "42");
}

TEST(iterHeaders, MultipleSameHeaders) {
    std::vector<std::pair<std::string, std::string>> headers;
    iterHeaders("GET / HTTP/1.1\r\nAccept: text/html\r\nAccept: application/json\r\n\r\n",
        [&](std::string_view n, std::string_view v) {
            headers.emplace_back(std::string(n), std::string(v));
        });
    ASSERT_EQ(headers.size(), 2u);
    EXPECT_EQ(headers[0].first, "Accept");
    EXPECT_EQ(headers[0].second, "text/html");
    EXPECT_EQ(headers[1].first, "Accept");
    EXPECT_EQ(headers[1].second, "application/json");
}

TEST(findHost, Simple) {
    auto [host, port] = findHost("GET / HTTP/1.1\r\nHost: example.com:8080\r\n\r\n");
    EXPECT_EQ(host, "example.com");
    EXPECT_EQ(port, "8080");
}

TEST(findHost, NoHost) {
    auto [host, port] = findHost("GET / HTTP/1.1\r\nContent-Length: 0\r\n\r\n");
    EXPECT_TRUE(host.empty());
}

TEST(findContentLength, Simple) {
    auto result = findContentLength("HTTP/1.1 200 OK\r\nContent-Length: 42\r\n\r\n");
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(*result, 42u);
}

TEST(findContentLength, NoContentLength) {
    auto result = findContentLength("HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n\r\n");
    EXPECT_FALSE(result.has_value());
}
