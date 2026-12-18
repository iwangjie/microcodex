#include "desktop.h"

#include <algorithm>
#include <filesystem>

#ifdef __APPLE__
#import <AppKit/AppKit.h>
#else
#include <termbox2.h>
#include <spawn.h>
#include <sys/wait.h>
extern char** environ;
#endif

#include "io.h"
#include "rex.h"

namespace microcodex {

constexpr std::size_t maximum_image_bytes = 3 * 1024 * 1024;

bool copyText(const std::string& text) {
#ifdef __APPLE__
    @autoreleasepool {
        NSString* value = [[NSString alloc] initWithBytes:text.data() length:text.size() encoding:NSUTF8StringEncoding];
        if (!value) return false;
        NSPasteboard* board = NSPasteboard.generalPasteboard;
        [board clearContents];
        return [board setString:value forType:NSPasteboardTypeString];
    }
#else
    const auto sequence = "\033]52;c;" + base64(text) + "\a";
    return tb_send(sequence.data(), sequence.size()) == TB_OK;
#endif
}

bool openLink(std::string target) {
    if (std::ranges::any_of(target, [](unsigned char byte) { return byte < 32 || byte == 127; })) return false;
    const bool web = target.starts_with("https://") || target.starts_with("http://");
    if (!web) {
        if (target.starts_with("file:///")) target.erase(0, 7);
        if (target.starts_with("sandbox:/")) target.erase(0, 8);
        if (target.contains(':')) return false;
        for (auto pos = target.find("%20"); pos != std::string::npos; pos = target.find("%20", pos + 1)) {
            target.replace(pos, 3, " ");
        }
        std::error_code error;
        auto file = std::filesystem::canonical(target, error);
        if (error || !std::filesystem::is_regular_file(file, error) || ::access(file.c_str(), X_OK) == 0) return false;
        constexpr std::string_view formats =
            ".mp4.mov.m4v.webm.mkv.mp3.wav.m4a.png.jpg.jpeg.webp.gif.pdf.txt.md.html.csv.docx.xlsx.pptx.";
        auto extension = file.extension().string();
        if (extension.size() < 2 || !formats.contains(extension + ".")) return false;
        target = file.string();
    }
#ifdef __APPLE__
    @autoreleasepool {
        NSString* value = [NSString stringWithUTF8String:target.c_str()];
        if (!value) return false;
        NSURL* url = web ? [NSURL URLWithString:value] : [NSURL fileURLWithPath:value];
        return url && [NSWorkspace.sharedWorkspace openURL:url];
    }
#else
    char opener[] = "xdg-open";
    char* args[] = {opener, target.data(), nullptr};
    pid_t child{};
    if (::posix_spawnp(&child, opener, nullptr, nullptr, args, environ) != 0) return false;
    int status = 0;
    while (::waitpid(child, &status, 0) < 0) {
        if (errno != EINTR) return false;
    }
    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
#endif
}

std::expected<std::string, std::string> imageFile(std::string path) {
    while (path.ends_with(' ')) path.pop_back();
    if (path.size() >= 2 && (path.front() == '\'' || path.front() == '"') && path.back() == path.front()) {
        path = path.substr(1, path.size() - 2);
    } else {
        for (auto pos = path.find("\\ "); pos != std::string::npos; pos = path.find("\\ ", pos + 1)) {
            path.erase(pos, 1);
        }
    }
    io::File file(path, O_RDONLY | O_NONBLOCK);
    struct stat info {};
    if (!file || ::fstat(file.get(), &info) || !S_ISREG(info.st_mode)) {
        return std::unexpected("Drop a single image path first");
    }
    if (info.st_size > static_cast<off_t>(maximum_image_bytes)) return std::unexpected("Image exceeds 3 MiB");
    auto data = file.readAt(0, static_cast<std::size_t>(info.st_size));
    if (!data) return std::unexpected("Could not read image");
    std::string type;
    if (data->starts_with("\x89PNG\r\n\x1a\n")) type = "png";
    else if (data->starts_with("\xff\xd8\xff")) type = "jpeg";
    else if (data->starts_with("RIFF") && data->size() >= 12 && data->compare(8, 4, "WEBP") == 0) type = "webp";
    else return std::unexpected("Expected PNG, JPEG or WebP");
    return "data:image/" + type + ";base64," + base64(*data);
}

#ifdef __APPLE__
std::expected<std::string, std::string> pasteboardImage(NSPasteboard* board) {
    @autoreleasepool {
        NSData* png = [board dataForType:NSPasteboardTypePNG];
        if (!png) {
            NSData* tiff = [board dataForType:NSPasteboardTypeTIFF];
            if (!tiff) return std::unexpected("No image on clipboard");
            NSBitmapImageRep* bitmap = [NSBitmapImageRep imageRepWithData:tiff];
            png = [bitmap representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
        }
        if (!png.length) return std::unexpected("Cannot convert clipboard image");
        if (png.length > maximum_image_bytes) return std::unexpected("Image exceeds 3 MiB");
        return "data:image/png;base64," + base64({static_cast<const char*>(png.bytes), png.length});
    }
}
#endif

std::expected<std::string, std::string> clipboardImage() {
#ifdef __APPLE__
    @autoreleasepool {
        return pasteboardImage(NSPasteboard.generalPasteboard);
    }
#else
    return std::unexpected("Drop an image path and press Ctrl+G");
#endif
}

}
