#pragma once

#include <string_view>

// The friend window's add field and the command window's Add Friend (#887). The request itself is
// GameLogic::Social::RequestFriend; this side tells the player why a request isn't sent.
namespace UI::Social
{
// Sends the friend request for `name` as the hero. The hero's own name sends nothing and shows "You cannot register
// your own ID."; an empty name sends nothing.
void RequestFriend(std::wstring_view name);
} // namespace UI::Social
