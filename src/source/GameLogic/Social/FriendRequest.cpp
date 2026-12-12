#include "stdafx.h"

#include "GameLogic/Social/FriendRequest.h"

#include "Network/Server/WSclient.h"

#include <string>

namespace GameLogic::Social
{
FriendRequestResult RequestFriend(std::wstring_view name, std::wstring_view heroName)
{
    const FriendRequestResult result = CheckFriendRequest(name, heroName);
    if (result != FriendRequestResult::Sent)
        return result;

    const std::wstring friendName(name);
    SocketClient->ToGameServer()->SendFriendAddRequest(MU_C16(friendName.c_str()));
    return result;
}
} // namespace GameLogic::Social
