#include "UI/Chat/ChatLineSplit.h"

#include <utility>

namespace UI::Chat
{
namespace
{
// How many characters of `text` fit behind `lead`; at least one, so the message always goes on.
size_t CharactersBehind(const std::wstring& lead, const std::wstring& text, int maxWidth,
                        const MeasureTextWidth& measureWidth)
{
    const std::wstring line = lead + text;
    size_t count = 1;
    while (count < text.size() && measureWidth(line.c_str(), lead.size() + count + 1) <= maxWidth)
        ++count;
    return count;
}
} // namespace

std::vector<std::wstring> SplitChatLines(const std::wstring& sender, const std::wstring& text, int maxWidth,
                                         const MeasureTextWidth& measureWidth)
{
    const std::wstring lead = sender.empty() ? std::wstring() : sender + SenderSeparator;
    std::vector<std::wstring> lines = WrapTextToWidth(lead + text, maxWidth, measureWidth);
    if (lines.empty() || text.empty())
        return {text};

    if (lines.front().starts_with(lead))
    {
        lines.front().erase(0, lead.size());
        return lines;
    }

    // The first word is too long to stand behind the name: it starts there anyway and breaks where the line ends,
    // rather than leaving the name on a line of its own.
    const size_t count = CharactersBehind(lead, text, maxWidth, measureWidth);
    std::vector<std::wstring> rest = WrapTextToWidth(text.substr(count), maxWidth, measureWidth);
    rest.insert(rest.begin(), text.substr(0, count));
    return rest;
}
} // namespace UI::Chat
