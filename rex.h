#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace microcodex {

std::string base64(std::string_view bytes);

class RexSession {
public:
    explicit RexSession(std::string_view executable);
    ~RexSession();
    void update(std::string_view state, std::string_view topic, const std::optional<std::string>& id);

private:
    void resume(const std::optional<std::string>& id);
    std::string program_;
    std::string title_;
    std::string state_;
    std::optional<std::string> id_;
};

}
