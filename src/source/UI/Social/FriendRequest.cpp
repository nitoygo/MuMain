#include "stdafx.h"

#include "GameLogic/Character/HeroState.h"
#include "UI/Social/FriendRequest.h"

#include "Engine/Object/ZzzCharacter.h"
#include "GameLogic/Social/FriendRequest.h"
#include "I18N/All.h"
#include "UI/Social/SocialUpdates.h"

void UI::Social::RequestFriend(std::wstring_view name)
{
    const std::wstring_view heroName =
        GameLogic::HeroState::Exists() ? std::wstring_view(GameLogic::HeroState::Name()) : std::wstring_view();
    if (GameLogic::Social::RequestFriend(name, heroName) == GameLogic::Social::FriendRequestResult::OwnName)
        ShowNotice(I18N::Game::YouCannotRegisterYourOwnID);
}
