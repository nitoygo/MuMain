#include <doctest.h>

#include "UI/Chat/ChatLineSplit.h"

#include <string>
#include <vector>

namespace
{
// Every character is one unit wide, so widths count characters.
int CountCharacters(const wchar_t*, size_t length)
{
    return static_cast<int>(length);
}

constexpr int LineWidth = 20;

std::vector<std::wstring> Split(const std::wstring& sender, const std::wstring& text)
{
    return UI::Chat::SplitChatLines(sender, text, LineWidth, CountCharacters);
}
} // namespace

TEST_CASE("a chat message that fits stays one line [ui][chat]")
{
    CHECK(Split(L"", L"hello") == std::vector<std::wstring>{L"hello"});
    // "Name : " and thirteen characters fill the line.
    CHECK(Split(L"Name", L"thirteen char") == std::vector<std::wstring>{L"thirteen char"});
}

TEST_CASE("the sender's name takes its width from the first chat line only [ui][chat]")
{
    CHECK(Split(L"Name", L"thirteen chars and twenty more here") ==
          std::vector<std::wstring>{L"thirteen", L"chars and twenty", L"more here"});
}

TEST_CASE("a long chat message loses no word [ui][chat]")
{
    const std::wstring text = L"selling full ancient set and wings in Lorencia now, whisper me";
    std::wstring joined;
    for (const std::wstring& line : Split(L"Name", text))
    {
        CHECK(line.size() <= LineWidth);
        joined += (joined.empty() ? L"" : L" ") + line;
    }
    CHECK(joined == text);
}

TEST_CASE("a word longer than a chat line starts behind the name [ui][chat]")
{
    CHECK(Split(L"Name", std::wstring(40, L'W')) ==
          std::vector<std::wstring>{std::wstring(13, L'W'), std::wstring(20, L'W'), std::wstring(7, L'W')});
}

TEST_CASE("a chat message without text is one empty line [ui][chat]")
{
    CHECK(Split(L"", L"") == std::vector<std::wstring>{L""});
    CHECK(Split(L"Name", L"") == std::vector<std::wstring>{L""});
}
