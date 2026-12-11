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
