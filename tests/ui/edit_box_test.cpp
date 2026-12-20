#include <kr/ui/edit_box.hpp>

#include <catch2/catch_test_macros.hpp>

using kr::platform::Input;
using kr::platform::Key;
using kr::ui::AllowedChars;
using kr::ui::EditBox;

TEST_CASE("EditBox inserts at the caret and backspaces", "[ui][edit]") {
    EditBox box(8);
    for (const char c : std::string("abc")) {
        CHECK(box.insert(c));
    }
    box.moveLeft();
    CHECK(box.insert('X'));
    CHECK(box.text() == "abXc");
    CHECK(box.caret() == 3);
    box.backspace();
    box.backspace();
    CHECK(box.text() == "ac");
    box.home();
    box.backspace(); // nothing before the caret
    CHECK(box.text() == "ac");
    box.erase();
    CHECK(box.text() == "c");
    box.end();
    CHECK(box.display() == "c|");
}

TEST_CASE("EditBox honours its maximum length and forbidden characters", "[ui][edit]") {
    EditBox box(3, "/");
    box.setText("abcdef");
    CHECK(box.text() == "abc");
    CHECK_FALSE(box.insert('d'));
    box.backspace();
    CHECK_FALSE(box.insert('/'));
    CHECK(box.insert('z'));
    CHECK(box.text() == "abz");
}

TEST_CASE("EditBox refuses characters outside its allowed set", "[ui][edit]") {
    EditBox ansi(8, AllowedChars::Ansi7);
    CHECK(ansi.insert(' '));
    CHECK(ansi.insert('}'));
    CHECK(ansi.insert('~'));
    CHECK_FALSE(ansi.insert('|'));
    CHECK_FALSE(ansi.insert('\n'));
    CHECK_FALSE(ansi.insert(static_cast<char>(0xE9)));

    EditBox digits(3, AllowedChars::Digits);
    CHECK_FALSE(digits.insert('a'));
    CHECK(digits.insert('0'));
    CHECK(digits.insert('9'));
    CHECK(digits.insert('5'));
    CHECK_FALSE(digits.insert('1')); // full

    EditBox text(8, AllowedChars::Text);
    CHECK(text.insert('|'));
    CHECK_FALSE(text.insert('\r'));
    CHECK_FALSE(text.insert('\n'));

    text.setLimits(1, AllowedChars::Digits);
    CHECK(text.text() == "|");
    CHECK_FALSE(text.insert('7')); // still full
    text.setLimits(0, AllowedChars::Digits);
    CHECK(text.text().empty());
    CHECK(text.caret() == 0);
}

TEST_CASE("EditBox applies a frame's typed text and keys", "[ui][edit]") {
    EditBox box(10);
    Input input;
    input.beginFrame();
    input.onChar(U'h');
    input.onChar(U'i');
    input.onChar(U'é'); // not ASCII: dropped
    input.onKey(Key::Left, true);
    CHECK(box.update(input));
    CHECK(box.text() == "hi");
    CHECK(box.caret() == 1);
    input.beginFrame();
    input.onKeyRepeat(Key::Backspace);
    CHECK(box.update(input));
    CHECK(box.text() == "i");
    CHECK(input.withoutKeys().typedText().empty());
}

TEST_CASE("EditBox selects with the extending moves and a typed character replaces it", "[ui][edit]") {
    EditBox box(16);
    box.setText("hello world");
    CHECK_FALSE(box.hasSelection());
    box.home();
    box.moveRight(true);
    box.moveRight(true);
    CHECK(box.selectedText() == "he");
    box.end(true);
    CHECK(box.selectedText() == "hello world");
    box.moveLeft(); // collapses to the near edge
    CHECK_FALSE(box.hasSelection());
    CHECK(box.caret() == 0);

    box.selectAll();
    CHECK(box.insert('x'));
    CHECK(box.text() == "x");
    CHECK(box.caret() == 1);
}

TEST_CASE("EditBox jumps by words and extends over them", "[ui][edit]") {
    EditBox box(32);
    box.setText("one  two three");
    box.moveWordLeft();
    CHECK(box.caret() == 9);
    box.moveWordLeft();
    CHECK(box.caret() == 5);
    box.moveWordRight(true);
    CHECK(box.caret() == 9);
    CHECK(box.selectedText() == "two ");
    box.moveWordRight();
    CHECK(box.caret() == 14);
    box.home();
    box.moveWordRight();
    CHECK(box.caret() == 5);
}

TEST_CASE("EditBox deletes the selection before a single character", "[ui][edit]") {
    EditBox box(16);
    box.setText("abcdef");
    box.setCaret(1);
    box.setCaret(4, true);
    box.backspace();
    CHECK(box.text() == "aef");
    CHECK(box.caret() == 1);
    box.selectAll();
    CHECK(box.cut() == "aef");
    CHECK(box.text().empty());
}

TEST_CASE("EditBox paste filters characters and respects the length", "[ui][edit]") {
    EditBox box(6, AllowedChars::Ansi7);
    box.setText("ab");
    CHECK(box.paste("c|d\r\né1234"));
    CHECK(box.text() == "abcd12");
    CHECK_FALSE(box.paste("z")); // full

    box.setCaret(1);
    box.setCaret(3, true);
    CHECK(box.paste("WXYZ")); // two characters are freed by the selection
    CHECK(box.text() == "aWXd12");
}

namespace {
    struct FakeClipboard final : kr::platform::Clipboard {
        std::string value;
        [[nodiscard]] std::string text() const override { return value; }
        void setText(std::string_view text) override { value = text; }
    };
}

TEST_CASE("EditBox copies, cuts and pastes through the input's clipboard", "[ui][edit]") {
    FakeClipboard clipboard;
    EditBox box(10, AllowedChars::Ansi7);
    box.setText("abcdef");
    Input input;
    input.setClipboard(&clipboard);

    input.beginFrame();
    input.onKey(Key::Ctrl, true);
    input.onKey(Key::A, true);
    input.onKey(Key::C, true);
    CHECK_FALSE(box.update(input));
    CHECK(clipboard.value == "abcdef");

    input.beginFrame();
    input.onKey(Key::X, true);
    CHECK(box.update(input));
    CHECK(box.text().empty());

    clipboard.value = "12|3\n45678901234";
    input.beginFrame();
    input.onKey(Key::V, true);
    CHECK(box.update(input));
    CHECK(box.text() == "1234567890"); // '|' and the line break dropped, cut at 10

    Input bare; // no clipboard: the shortcuts do nothing
    bare.beginFrame();
    bare.onKey(Key::Ctrl, true);
    bare.onKey(Key::V, true);
    CHECK_FALSE(box.update(bare));
}
