#pragma once

#include <expected>
#include <string>

namespace microcodex {

bool copyText(const std::string& text);
bool openLink(std::string target);
std::expected<std::string, std::string> imageFile(std::string path);
std::expected<std::string, std::string> clipboardImage();

}
