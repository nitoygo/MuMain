#pragma once

#include <string_view>

// Asking the friend server to add a friend (#887). The friend window and the command window call it through
// UI::Social::RequestFriend, which tells the player when a request is refused.
namespace GameLogic::Social
{
enum class FriendRequestResult
{
    Sent,
    // No name: nothing is sent.
    EmptyName,
    // The player's own character: nothing is sent, so no popup asks the player to accept themselves.
    OwnName,
};

// Whether `name` is the player's own character, `heroName`. Names compare as the gift box compares them: exactly.
[[nodiscard]] constexpr bool IsOwnName(std::wstring_view name, std::wstring_view heroName)
{
    return !name.empty() && name == heroName;
}

// What a request for `name` does when the player's character is `heroName`, without sending it.
[[nodiscard]] constexpr FriendRequestResult CheckFriendRequest(std::wstring_view name, std::wstring_view heroName)
{
    if (name.empty())
        return FriendRequestResult::EmptyName;
    if (IsOwnName(name, heroName))
        return FriendRequestResult::OwnName;
    return FriendRequestResult::Sent;
}

// Sends the friend request for `name` unless CheckFriendRequest refuses it, and says which.
FriendRequestResult RequestFriend(std::wstring_view name, std::wstring_view heroName);
} // namespace GameLogic::Social
