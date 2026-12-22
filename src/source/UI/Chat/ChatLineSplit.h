#pragma once

#include "Core/Text/TextLineWrap.h"

#include <string>
#include <vector>

// How a chat message is spread over the lines of the chat log.
namespace UI::Chat
{
// What the log puts between a sender's name and the message.
inline constexpr const wchar_t* SenderSeparator = L" : ";

// The widest line of the log, in dp: the narrowest space a bundled theme gives one, classic's framed window with its
// scrollbar shown. One width for every theme and for the log with and without its frame, as the lines already in the
// log are not split again when either changes.
inline constexpr float ChatLineWidth = 237.0f;

// The message as lines no wider than `maxWidth`, in the unit `measureWidth` answers in. The log draws the sender
// in front of the first line, so that line is shorter by it; the lines come without it. Never empty: a message
// without text is one empty line.
std::vector<std::wstring> SplitChatLines(const std::wstring& sender, const std::wstring& text, int maxWidth,
                                         const MeasureTextWidth& measureWidth);
} // namespace UI::Chat
