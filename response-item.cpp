// SPDX-FileCopyrightText: 2026 Paolo Anzani
// SPDX-License-Identifier: Apache-2.0

#include "response-item.h"

#include <algorithm>
#include <expected>
#include <vector>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "json.h"

namespace microcodex {

namespace {

std::expected<std::string, std::string> messageText(const std::string_view item) {
    auto content = json::findJsonMember(item, "content");
    if (!content) {
        return std::unexpected(content.error());
    }
    const std::optional<std::string_view>& content_json = *content;
    if (!content_json) {
        return std::unexpected("Response message has no content");
    }
    auto parts = json::jsonArrayElements(*content_json);
    if (!parts) {
        return std::unexpected(parts.error());
    }

    std::string text;
    std::vector<std::string> sources;
    for (const std::string_view part : *parts) {
        auto type = json::requiredJsonString(part, "type");
        if (!type) {
            return std::unexpected(type.error());
        }
        if (*type != "input_text" && *type != "output_text") {
            continue;
        }
        auto part_text = json::requiredJsonString(part, "text");
        if (!part_text) {
            return std::unexpected(part_text.error());
        }
        text += *part_text;
        if (*type != "output_text") continue;
        auto annotations = json::findJsonMember(part, "annotations");
        if (!annotations || !*annotations) continue;
        auto entries = json::jsonArrayElements(**annotations);
        if (!entries) continue;
        for (auto entry : *entries) {
            if (json::requiredJsonString(entry, "type").value_or("") != "url_citation") continue;
            auto url = json::requiredJsonString(entry, "url");
            if (!url || !(url->starts_with("https://") || url->starts_with("http://")) ||
                std::ranges::any_of(*url, [](unsigned char byte) { return byte <= 32 || byte == 127; })) continue;
            if (!std::ranges::contains(sources, *url)) sources.push_back(std::move(*url));
        }
    }
    const auto original_size = text.size();
    for (const auto& source : sources) {
        if (!std::string_view(text).substr(0, original_size).contains(source)) text += "\n" + source;
    }
    return text;
}

}  // namespace

std::string userMessageItem(const std::string_view message, const std::vector<ImageAttachment>& images) {
    std::string item = R"({"type":"message","role":"user","content":[{"type":"input_text","text":)";
    json::appendJsonString(item, message);
    for (const auto& image : images) {
        item += R"(},{"type":"input_image","image_url":)";
        json::appendJsonString(item, image.url);
    }
    item += "}]}";
    return item;
}

std::string assistantMessageItem(const std::string_view message) {
    std::string item = R"({"type":"message","role":"assistant","content":[{"type":"output_text","text":)";
    json::appendJsonString(item, message);
    item += "}]}";
    return item;
}

std::string toolOutputItem(const CodexToolOutput& output) {
    std::string item = R"({"type":"function_call_output","call_id":)";
    json::appendJsonString(item, output.call_id);
    item += ",\"output\":";
    json::appendJsonString(item, output.output);
    item += '}';
    return item;
}

std::expected<std::string, std::string> responseItemType(const std::string_view item) {
    return json::requiredJsonString(item, "type");
}

std::expected<std::optional<ResponseMessage>, std::string> responseMessage(const std::string_view item) {
    auto type = responseItemType(item);
    if (!type) {
        return std::unexpected(type.error());
    }
    if (*type != "message") {
        return std::optional<ResponseMessage>{};
    }

    auto role = json::requiredJsonString(item, "role");
    auto text = messageText(item);
    if (!role || !text) {
        return std::unexpected(!role ? role.error() : text.error());
    }
    return std::optional<ResponseMessage>(ResponseMessage{
        .role = std::move(*role),
        .text = std::move(*text),
    });
}

std::expected<std::optional<CodexToolCall>, std::string> responseToolCall(const std::string_view item) {
    auto type = responseItemType(item);
    if (!type) {
        return std::unexpected(type.error());
    }
    if (*type != "function_call") {
        return std::optional<CodexToolCall>{};
    }

    auto call_id = json::requiredJsonString(item, "call_id");
    auto name = json::requiredJsonString(item, "name");
    auto arguments = json::requiredJsonString(item, "arguments");
    if (!call_id || !name || !arguments) {
        return std::unexpected("Invalid function_call response item");
    }
    return std::optional<CodexToolCall>(CodexToolCall{
        .call_id = std::move(*call_id),
        .name = std::move(*name),
        .arguments = std::move(*arguments),
    });
}

std::expected<std::optional<CodexToolOutput>, std::string> responseToolOutput(const std::string_view item) {
    auto type = responseItemType(item);
    if (!type) {
        return std::unexpected(type.error());
    }
    if (*type != "function_call_output") {
        return std::optional<CodexToolOutput>{};
    }

    auto call_id = json::requiredJsonString(item, "call_id");
    auto output = json::requiredJsonString(item, "output");
    if (!call_id || !output) {
        return std::unexpected("Invalid function_call_output response item");
    }
    return std::optional<CodexToolOutput>(CodexToolOutput{
        .call_id = std::move(*call_id),
        .output = std::move(*output),
    });
}

}  // namespace microcodex
