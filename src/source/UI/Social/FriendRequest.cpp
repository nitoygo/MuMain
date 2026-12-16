#include "stdafx.h"

#include "UI/Social/FriendRequest.h"

#include "Engine/Object/ZzzCharacter.h"
#include "GameLogic/Social/FriendRequest.h"
#include "I18N/All.h"
#include "UI/Social/SocialUpdates.h"

void UI::Social::RequestFriend(std::wstring_view name)
{
    const std::wstring_view heroName = Hero != nullptr ? std::wstring_view(Hero->ID) : std::wstring_view();
    if (GameLogic::Social::RequestFriend(name, heroName) == GameLogic::Social::FriendRequestResult::OwnName)
        ShowNotice(I18N::Game::YouCannotRegisterYourOwnID);
}
