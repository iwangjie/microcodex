#include "../ui.cpp"
#include <cassert>

static std::string copied, opened;
bool microcodex::copyText(const std::string& text) { copied = text; return true; }
bool microcodex::openLink(std::string target) { opened = target; return true; }

int main() {
    UiState state{};
    auto prefix = lineWithPrefix({{"› "}});
    state.rows = wrapStyledText("中文ab\ncd", 6, prefix, prefix);
    state.links.push_back({0, 2, 6, std::make_shared<std::string>("link")});
    auto mouse = [&](int key, int x, int y, int mod = 0) {
        tb_event e{};
        e.key = key;
        e.x = x;
        e.y = y;
        e.mod = mod;
        handleSelection(state, e);
    };
    mouse(TB_KEY_MOUSE_LEFT, 3, 2);
    mouse(TB_KEY_MOUSE_LEFT, 3, 0, TB_MOD_MOTION);
    assert(copied.empty());
    mouse(TB_KEY_MOUSE_RELEASE, 3, 0);
    assert(copied == "中文ab\ncd" && opened.empty());
    mouse(TB_KEY_MOUSE_LEFT, 2, 0);
    mouse(TB_KEY_MOUSE_RELEASE, 4, 0);
    assert(copied == "中文" && opened.empty());
    mouse(TB_KEY_MOUSE_LEFT, 2, 0);
    mouse(TB_KEY_MOUSE_RELEASE, 2, 0);
    assert(opened == "link" && copied == "中文" && !state.dragged);
}
