#include "stdafx.h"

#include "Network/ServerCommands.h"

#include "Dotnet/Connection.h"
#include "Dotnet/PacketFunctions_ClientToServer.h"
#include "Dotnet/PacketFunctions_ConnectServer.h"

// The client's connection (Network/Server/WSclient.h), declared here so this file needs none of that header's UI
// includes.
extern Connection* SocketClient;

namespace
{
PacketFunctions_ClientToServer& Server()
{
    return *SocketClient->ToGameServer();
}
} // namespace

namespace Network::GameServer
{
bool HasConnection()
{
    return SocketClient != nullptr && SocketClient->ToGameServer() != nullptr;
}

void SendAddMasterSkillPoint(std::uint16_t skillId)
{
    Server().SendAddMasterSkillPoint(skillId);
}

void SendAvailableQuestsRequest()
{
    Server().SendAvailableQuestsRequest();
}

void SendBloodCastleEnterRequest(std::uint8_t castleLevel, std::uint8_t ticketItemInventoryIndex)
{
    Server().SendBloodCastleEnterRequest(castleLevel, ticketItemInventoryIndex);
}

void SendBuyItemFromNpcRequest(std::uint8_t itemSlot)
{
    Server().SendBuyItemFromNpcRequest(itemSlot);
}

void SendCashShopItemBuyRequest(std::uint32_t packageMainIndex, std::uint32_t category, std::uint32_t productMainIndex,
                                std::uint16_t itemIndex, std::uint32_t coinIndex, std::uint8_t mileageFlag)
{
    Server().SendCashShopItemBuyRequest(packageMainIndex, category, productMainIndex, itemIndex, coinIndex,
                                        mileageFlag);
}

void SendCashShopItemGiftRequest(std::uint32_t packageMainIndex, std::uint32_t category, std::uint32_t productMainIndex,
                                 std::uint16_t itemIndex, std::uint32_t coinIndex, std::uint8_t mileageFlag,
                                 const char16_t* giftReceiverName, const char16_t* giftText)
{
    Server().SendCashShopItemGiftRequest(packageMainIndex, category, productMainIndex, itemIndex, coinIndex,
                                         mileageFlag, giftReceiverName, giftText);
}

void SendCashShopOpenState(std::uint8_t isClosed)
{
    Server().SendCashShopOpenState(isClosed);
}

void SendCashShopPointInfoRequest()
{
    Server().SendCashShopPointInfoRequest();
}

void SendCashShopStorageItemConsumeRequest(std::uint32_t baseItemCode, std::uint32_t mainItemCode,
                                           std::uint16_t itemIndex, std::uint8_t productType)
{
    Server().SendCashShopStorageItemConsumeRequest(baseItemCode, mainItemCode, itemIndex, productType);
}

void SendCashShopStorageListRequest(std::uint32_t pageIndex, std::uint8_t inventoryType)
{
    Server().SendCashShopStorageListRequest(pageIndex, inventoryType);
}

void SendCastleGuildCommand(std::uint8_t team, std::uint8_t positionX, std::uint8_t positionY,
                            CastleSiegeGuildCommandType command)
{
    Server().SendCastleGuildCommand(team, positionX, positionY, command);
}

void SendCastleOwnerListRequest()
{
    Server().SendCastleOwnerListRequest();
}

void SendCastleSiegeGateListRequest()
{
    Server().SendCastleSiegeGateListRequest();
}

void SendCastleSiegeHuntingZoneEnterRequest(std::uint32_t money)
{
    Server().SendCastleSiegeHuntingZoneEnterRequest(money);
}

void SendCastleSiegeHuntingZoneEntranceSetting(std::uint8_t isPublic)
{
    Server().SendCastleSiegeHuntingZoneEntranceSetting(isPublic);
}

void SendCastleSiegeMarkRegistration(std::uint8_t itemIndex)
{
    Server().SendCastleSiegeMarkRegistration(itemIndex);
}

void SendCastleSiegeRegisteredGuildsListRequest()
{
    Server().SendCastleSiegeRegisteredGuildsListRequest();
}

void SendCastleSiegeRegistrationRequest()
{
    Server().SendCastleSiegeRegistrationRequest();
}

void SendCastleSiegeRegistrationStateRequest()
{
    Server().SendCastleSiegeRegistrationStateRequest();
}

void SendCastleSiegeStatueListRequest()
{
    Server().SendCastleSiegeStatueListRequest();
}

void SendCastleSiegeTaxChangeRequest(CastleSiegeTaxType taxType, std::uint32_t taxValue)
{
    Server().SendCastleSiegeTaxChangeRequest(taxType, taxValue);
}

void SendCastleSiegeTaxInfoRequest()
{
    Server().SendCastleSiegeTaxInfoRequest();
}

void SendCastleSiegeUnregisterRequest(std::uint8_t isGivingUp)
{
    Server().SendCastleSiegeUnregisterRequest(isGivingUp);
}

void SendChaosMachineMixRequest(ChaosMachineMixType mixType, std::uint8_t socketSlot)
{
    Server().SendChaosMachineMixRequest(mixType, socketSlot);
}

void SendChatRoomCreateRequest(const char16_t* friendName)
{
    Server().SendChatRoomCreateRequest(friendName);
}

void SendChatRoomInvitationRequest(const char16_t* friendName, std::uint16_t roomId, std::uint32_t requestId)
{
    Server().SendChatRoomInvitationRequest(friendName, roomId, requestId);
}

void SendCloseNpcRequest()
{
    Server().SendCloseNpcRequest();
}

void SendCraftingDialogCloseRequest()
{
    Server().SendCraftingDialogCloseRequest();
}

void SendCreateCharacter(const char16_t* name, CharacterClassNumber class_)
{
    Server().SendCreateCharacter(name, class_);
}

void SendCrywolfChaosRateBenefitRequest()
{
    Server().SendCrywolfChaosRateBenefitRequest();
}

void SendDeleteCharacter(const char16_t* name, const char16_t* securityCode)
{
    Server().SendDeleteCharacter(name, securityCode);
}

void SendDevilSquareEnterRequest(std::uint8_t squareLevel, std::uint8_t ticketItemInventoryIndex)
{
    Server().SendDevilSquareEnterRequest(squareLevel, ticketItemInventoryIndex);
}

void SendDoppelgangerEnterRequest(std::uint8_t ticketItemSlot)
{
    Server().SendDoppelgangerEnterRequest(ticketItemSlot);
}

void SendDropItemRequest(std::uint8_t targetX, std::uint8_t targetY, std::uint8_t itemSlot)
{
    Server().SendDropItemRequest(targetX, targetY, itemSlot);
}

void SendDuelChannelJoinRequest(std::uint8_t channelId)
{
    Server().SendDuelChannelJoinRequest(channelId);
}

void SendDuelChannelQuitRequest(std::uint8_t channelId)
{
    Server().SendDuelChannelQuitRequest(channelId);
}

void SendDuelStartRequest(std::uint16_t playerId, const char16_t* playerName)
{
    Server().SendDuelStartRequest(playerId, playerName);
}

void SendDuelStopRequest()
{
    Server().SendDuelStopRequest();
}

void SendEnterEmpireGuardianEvent(std::uint8_t itemSlot)
{
    Server().SendEnterEmpireGuardianEvent(itemSlot);
}

void SendEnterMarketPlaceRequest()
{
    Server().SendEnterMarketPlaceRequest();
}

void SendEventChipExitDialog()
{
    Server().SendEventChipExitDialog();
}

void SendEventChipRegistrationRequest(std::uint8_t type, std::uint8_t itemIndex)
{
    Server().SendEventChipRegistrationRequest(type, itemIndex);
}

void SendFireCatapultRequest(std::uint16_t catapultId, std::uint8_t targetAreaIndex)
{
    Server().SendFireCatapultRequest(catapultId, targetAreaIndex);
}

void SendFriendAddResponse(std::uint8_t accepted, const char16_t* friendRequesterName)
{
    Server().SendFriendAddResponse(accepted, friendRequesterName);
}

void SendFriendDelete(const char16_t* friendName)
{
    Server().SendFriendDelete(friendName);
}

void SendFriendListRequest()
{
    Server().SendFriendListRequest();
}

void SendGensJoinRequest(GensType gensType)
{
    Server().SendGensJoinRequest(gensType);
}

void SendGensLeaveRequest()
{
    Server().SendGensLeaveRequest();
}

void SendGensRankingRequest()
{
    Server().SendGensRankingRequest();
}

void SendGensRewardRequest(GensType gensType)
{
    Server().SendGensRewardRequest(gensType);
}

void SendGuildCreateRequest(const char16_t* guildName, const std::uint8_t* guildEmblem,
                            std::uint32_t guildEmblemByteLength)
{
    Server().SendGuildCreateRequest(guildName, guildEmblem, guildEmblemByteLength);
}

void SendGuildJoinRequest(std::uint16_t guildMasterPlayerId)
{
    Server().SendGuildJoinRequest(guildMasterPlayerId);
}

void SendGuildKickPlayerRequest(const char16_t* playerName, const char16_t* securityCode)
{
    Server().SendGuildKickPlayerRequest(playerName, securityCode);
}

void SendGuildListRequest()
{
    Server().SendGuildListRequest();
}

void SendGuildMasterAnswer(std::uint8_t showCreationDialog)
{
    Server().SendGuildMasterAnswer(showCreationDialog);
}

void SendGuildRelationshipChangeRequest(GuildRelationshipType relationshipType, GuildRequestType requestType,
                                        std::uint16_t targetPlayerId)
{
    Server().SendGuildRelationshipChangeRequest(relationshipType, requestType, targetPlayerId);
}

void SendGuildRelationshipChangeResponse(GuildRelationshipType relationshipType, GuildRequestType requestType,
                                         std::uint8_t response, std::uint16_t targetPlayerId)
{
    Server().SendGuildRelationshipChangeResponse(relationshipType, requestType, response, targetPlayerId);
}

void SendGuildRoleAssignRequest(std::uint32_t role, const char16_t* playerName, std::uint8_t type)
{
    Server().SendGuildRoleAssignRequest(role, playerName, type);
}

void SendIllusionTempleEnterRequest(std::uint8_t mapNumber, std::uint8_t itemSlot)
{
    Server().SendIllusionTempleEnterRequest(mapNumber, itemSlot);
}

void SendIllusionTempleRewardRequest()
{
    Server().SendIllusionTempleRewardRequest();
}

void SendIllusionTempleSkillRequest(std::uint16_t skillNumber, std::uint16_t targetObjectIndex, std::uint8_t distance)
{
    Server().SendIllusionTempleSkillRequest(skillNumber, targetObjectIndex, distance);
}

void SendIncreaseCharacterStatPoint(CharacterStatAttribute statType)
{
    Server().SendIncreaseCharacterStatPoint(statType);
}

void SendInventoryRequest()
{
    Server().SendInventoryRequest();
}

void SendKanturuEnterRequest()
{
    Server().SendKanturuEnterRequest();
}

void SendKanturuInfoRequest()
{
    Server().SendKanturuInfoRequest();
}

void SendLegacyQuestStateSetRequest(std::uint8_t questNumber, LegacyQuestState newState)
{
    Server().SendLegacyQuestStateSetRequest(questNumber, newState);
}

void SendLetterDeleteRequest(std::uint16_t letterIndex)
{
    Server().SendLetterDeleteRequest(letterIndex);
}

void SendLetterReadRequest(std::uint16_t letterIndex)
{
    Server().SendLetterReadRequest(letterIndex);
}

void SendLetterSendRequest(std::uint32_t letterId, const char16_t* receiver, const char16_t* title,
                           std::uint8_t rotation, std::uint8_t animation, std::uint16_t messageLength,
                           const char16_t* message)
{
    Server().SendLetterSendRequest(letterId, receiver, title, rotation, animation, messageLength, message);
}

void SendLogOut(LogOutType type)
{
    Server().SendLogOut(type);
}

void SendLogin(const wchar_t* username, const wchar_t* password, const std::uint8_t* clientVersion,
               const std::uint8_t* clientSerial)
{
    Server().SendLogin(username, password, clientVersion, clientSerial);
}

void SendLuckyCoinCountRequest()
{
    Server().SendLuckyCoinCountRequest();
}

void SendLuckyCoinExchangeRequest(std::uint32_t coinCount)
{
    Server().SendLuckyCoinExchangeRequest(coinCount);
}

void SendLuckyCoinRegistrationRequest()
{
    Server().SendLuckyCoinRegistrationRequest();
}

void SendLuckyNumberRequest(const char16_t* serial1, const char16_t* serial2, const char16_t* serial3)
{
    Server().SendLuckyNumberRequest(serial1, serial2, serial3);
}

void SendMagicEffectCancelRequest(std::uint16_t skillId, std::uint16_t playerId)
{
    Server().SendMagicEffectCancelRequest(skillId, playerId);
}

void SendMiniGameEventCountRequest(MiniGameType miniGame)
{
    Server().SendMiniGameEventCountRequest(miniGame);
}

void SendMiniGameOpeningStateRequest(MiniGameType eventType, std::uint8_t eventLevel)
{
    Server().SendMiniGameOpeningStateRequest(eventType, eventLevel);
}

void SendNpcBuffRequest()
{
    Server().SendNpcBuffRequest();
}

void SendPartyInviteRequest(std::uint16_t targetPlayerId)
{
    Server().SendPartyInviteRequest(targetPlayerId);
}

void SendPartyListRequest()
{
    Server().SendPartyListRequest();
}

void SendPartyPlayerKickRequest(std::uint8_t playerIndex)
{
    Server().SendPartyPlayerKickRequest(playerIndex);
}

void SendPetInfoRequest(PetType pet, StorageType storage, std::uint8_t itemSlot)
{
    Server().SendPetInfoRequest(pet, storage, itemSlot);
}

void SendPlayerShopClose()
{
    Server().SendPlayerShopClose();
}

void SendPlayerShopItemBuyRequest(std::uint16_t playerId, const char16_t* playerName, std::uint8_t itemSlot)
{
    Server().SendPlayerShopItemBuyRequest(playerId, playerName, itemSlot);
}

void SendPlayerShopItemListRequest(std::uint16_t playerId, const char16_t* playerName)
{
    Server().SendPlayerShopItemListRequest(playerId, playerName);
}

void SendPlayerShopOpen(const char16_t* storeName)
{
    Server().SendPlayerShopOpen(storeName);
}

void SendPlayerShopSetItemPrice(std::uint8_t itemSlot, std::uint32_t price)
{
    Server().SendPlayerShopSetItemPrice(itemSlot, price);
}

void SendPlayerShopSetItemPriceExtended(std::uint32_t moneyPrice, std::uint16_t priceItemType,
                                        std::uint16_t requiredItemAmount, std::uint8_t itemSlot)
{
    Server().SendPlayerShopSetItemPriceExtended(moneyPrice, priceItemType, requiredItemAmount, itemSlot);
}

void SendPublicChatMessage(const char16_t* character, const char16_t* message)
{
    Server().SendPublicChatMessage(character, message);
}

void SendQuestCancelRequest(std::uint16_t questNumber, std::uint16_t questGroup)
{
    Server().SendQuestCancelRequest(questNumber, questGroup);
}

void SendQuestClientActionRequest(std::uint16_t questNumber, std::uint16_t questGroup)
{
    Server().SendQuestClientActionRequest(questNumber, questGroup);
}

void SendQuestCompletionRequest(std::uint16_t questNumber, std::uint16_t questGroup)
{
    Server().SendQuestCompletionRequest(questNumber, questGroup);
}

void SendQuestProceedRequest(std::uint16_t questNumber, std::uint16_t questGroup, QuestProceedAction proceedAction)
{
    Server().SendQuestProceedRequest(questNumber, questGroup, proceedAction);
}

void SendQuestSelectRequest(std::uint16_t questNumber, std::uint16_t questGroup, std::uint8_t selectedTextIndex)
{
    Server().SendQuestSelectRequest(questNumber, questGroup, selectedTextIndex);
}

void SendQuestStateRequest(std::uint16_t questNumber, std::uint16_t questGroup)
{
    Server().SendQuestStateRequest(questNumber, questGroup);
}

void SendRemoveAllianceGuildRequest(const char16_t* guildName)
{
    Server().SendRemoveAllianceGuildRequest(guildName);
}

void SendRemoveVaultPin(const char16_t* password)
{
    Server().SendRemoveVaultPin(password);
}

void SendRequestAllianceList()
{
    Server().SendRequestAllianceList();
}

void SendResetCharacterPointRequest()
{
    Server().SendResetCharacterPointRequest();
}

void SendSellItemToNpcRequest(std::uint8_t itemSlot)
{
    Server().SendSellItemToNpcRequest(itemSlot);
}

void SendSetFriendOnlineState(std::uint8_t onlineState)
{
    Server().SendSetFriendOnlineState(onlineState);
}

void SendSetTradeMoney(std::uint32_t amount)
{
    Server().SendSetTradeMoney(amount);
}

void SendSetVaultPin(std::uint16_t pin, const char16_t* password)
{
    Server().SendSetVaultPin(pin, password);
}

void SendTalkToNpcRequest(std::uint16_t npcId)
{
    Server().SendTalkToNpcRequest(npcId);
}

void SendTradeButtonStateChange(TradeButtonState newState)
{
    Server().SendTradeButtonStateChange(newState);
}

void SendTradeCancel()
{
    Server().SendTradeCancel();
}

void SendTradeRequest(std::uint16_t playerId)
{
    Server().SendTradeRequest(playerId);
}

void SendTradeRequestResponse(std::uint8_t tradeAccepted)
{
    Server().SendTradeRequestResponse(tradeAccepted);
}

void SendUnlockVault(std::uint16_t pin, const char16_t* password)
{
    Server().SendUnlockVault(pin, password);
}

void SendVaultClosed()
{
    Server().SendVaultClosed();
}

void SendVaultMoveMoneyRequest(VaultMoneyMoveDirection direction, std::uint32_t amount)
{
    Server().SendVaultMoveMoneyRequest(direction, amount);
}

void SendWarpCommandRequest(std::uint32_t commandKey, std::uint16_t warpInfoIndex)
{
    Server().SendWarpCommandRequest(commandKey, warpInfoIndex);
}

void SendWhisperMessage(const char16_t* receiverName, const char16_t* message)
{
    Server().SendWhisperMessage(receiverName, message);
}
} // namespace Network::GameServer

namespace Network::ConnectServer
{
void SendConnectionInfoRequest(std::uint16_t serverId)
{
    SocketClient->ToConnectServer()->SendConnectionInfoRequest(serverId);
}
} // namespace Network::ConnectServer
