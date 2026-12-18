#include "rex.h"

#include <bearssl_hash.h>
#include <unistd.h>

#include <array>
#include <cstdlib>
#include <ctime>
#include <filesystem>

#include "styled-text.h"

namespace microcodex {

std::string base64(const std::string_view bytes) {
    constexpr std::string_view alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string encoded;
    encoded.reserve((bytes.size() + 2) / 3 * 4);
    unsigned buffer = 0;
    unsigned bits = 0;
    for (const char byte : bytes) {
        buffer = (buffer << 8) | static_cast<unsigned char>(byte);
        bits += 8;
        while (bits >= 6) {
            bits -= 6;
            encoded += alphabet[(buffer >> bits) & 63];
        }
    }
    if (bits) encoded += alphabet[(buffer << (6 - bits)) & 63];
    while (encoded.size() % 4) encoded += '=';
    return encoded;
}

namespace {

void report(std::string_view bytes) {
    while (!bytes.empty()) {
        const auto count = ::write(STDOUT_FILENO, bytes.data(), bytes.size());
        if (count <= 0) break;
        bytes.remove_prefix(static_cast<std::size_t>(count));
    }
}

std::string label(std::string_view topic) {
    std::string title = "mc";
    for (std::size_t offset = 0; offset < topic.size() && title.size() < 64;) {
        const auto [point, length] = ui::decodeCodepoint(topic, offset);
        if (!length || point < 32 || (point >= 127 && point <= 159) || point == 0xfffd ||
            (point >= 0x202a && point <= 0x202e) || (point >= 0x2066 && point <= 0x2069)) break;
        if (offset == 0) title += " · ";
        title += topic.substr(offset, length);
        offset += length;
    }
    return title;
}

}

RexSession::RexSession(std::string_view executable) {
    if (!std::getenv("REX_BLOCK") || !::isatty(STDOUT_FILENO)) return;
    program_ = std::filesystem::path(executable).filename().string();
    report("\033[22;2t");
}

void RexSession::resume(const std::optional<std::string>& id) {
    const char* token = std::getenv("OSC7577_TOKEN");
    if (!token || !*token || id == id_) return;
    id_ = id;
    std::string body = "pid=" + std::to_string(::getpid()) + ":time=" + std::to_string(std::time(nullptr));
    if (id) {
        body += ":argv=" + base64(program_) + "," + base64("resume") + "," + base64(*id);
    } else {
        body += ":clear=1";
    }
    br_sha256_context hash{};
    br_sha256_init(&hash);
    br_sha256_update(&hash, body.data(), body.size());
    br_sha256_update(&hash, ":", 1);
    br_sha256_update(&hash, token, std::string_view(token).size());
    std::array<unsigned char, br_sha256_SIZE> digest{};
    br_sha256_out(&hash, digest.data());
    body += ":mac=";
    constexpr std::string_view hex = "0123456789abcdef";
    for (const auto byte : digest) {
        body += hex[byte >> 4];
        body += hex[byte & 15];
    }
    report("\033]7577;" + body + "\033\\");
}

void RexSession::update(std::string_view state, std::string_view topic, const std::optional<std::string>& id) {
    if (program_.empty()) return;
    resume(id);
    auto title = label(topic);
    if (title == title_ && state == state_) return;
    if (title != title_) report("\033]2;" + title + "\033\\");
    title_ = std::move(title);
    state_ = state;
    report("\033]7501;state=" + state_ + ":app=microcodex:title=" + base64(title_) +
           (state == "blocked" ? ":kind=question" : "") + "\033\\");
}

RexSession::~RexSession() {
    if (program_.empty()) return;
    resume(std::nullopt);
    report("\033]7501;state=clear\033\\\033[23;2t");
}

}
