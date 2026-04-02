#include "headers.h"

#include <charconv>
#include <ranges>
#include <string_view>

using namespace std::string_view_literals;

void iterHeaders(std::string_view req, Callback&& callback) {
    bool first = true;
    for (auto&& line_range : req | std::views::split("\r\n"sv)) {
        std::string_view line(line_range.begin(), line_range.end());
        if (first) {
            first = false;
            continue;
        }
        if (line.empty()) continue;
        auto sep = line.find(": "sv);
        if (sep != std::string_view::npos) {
            callback(line.substr(0, sep), line.substr(sep + 2));
        }
    }
}

std::pair<std::string, std::string> findHost(std::string_view req) {
    std::string host, port = "80";
    iterHeaders(req, [&](std::string_view name, std::string_view value) {
        if (name == "Host"sv) {
            auto colon = value.find(':');
            if (colon != std::string_view::npos) {
                host = value.substr(0, colon);
                port = value.substr(colon + 1);
            } else {
                host = value;
            }
        }
    });
    return {host, port};
}

std::optional<size_t> findContentLength(std::string_view rsp) {
    std::optional<size_t> result;
    iterHeaders(rsp, [&](std::string_view name, std::string_view value) {
        if (name == "Content-Length"sv) {
            size_t len = 0;
            auto [ptr, ec] = std::from_chars(value.data(), value.data() + value.size(), len);
            if (ec == std::errc{}) {
                result = len;
            }
        }
    });
    return result;
}
