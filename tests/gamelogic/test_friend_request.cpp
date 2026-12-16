#include <doctest.h>

#include "GameLogic/Social/FriendRequest.h"

using GameLogic::Social::CheckFriendRequest;
using GameLogic::Social::FriendRequestResult;
using GameLogic::Social::IsOwnName;

// Issue #887: adding your own character as a friend must be refused on the client.
TEST_CASE("IsOwnName matches only the hero's exact name")
{
    CHECK(IsOwnName(L"Hero", L"Hero"));
    CHECK_FALSE(IsOwnName(L"Hero2", L"Hero"));
    CHECK_FALSE(IsOwnName(L"Her", L"Hero"));
    CHECK_FALSE(IsOwnName(L"hero", L"Hero"));
}

TEST_CASE("IsOwnName is false for an empty name")
{
    CHECK_FALSE(IsOwnName(L"", L""));
    CHECK_FALSE(IsOwnName(L"", L"Hero"));
}

TEST_CASE("A friend request is sent only for another character's name")
{
    CHECK(CheckFriendRequest(L"Friend", L"Hero") == FriendRequestResult::Sent);
    CHECK(CheckFriendRequest(L"Hero", L"Hero") == FriendRequestResult::OwnName);
    CHECK(CheckFriendRequest(L"", L"Hero") == FriendRequestResult::EmptyName);
    // Without a hero, any name is another character's.
    CHECK(CheckFriendRequest(L"Friend", L"") == FriendRequestResult::Sent);
}
