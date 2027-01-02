#pragma once

#include <cstdint>

#include "Dotnet/PacketFunctions_ClientToServer_Enums.h"
#include "Dotnet/PacketFunctions_CommonEnums.h"

// What the windows ask of the servers, without naming the client's connection (SocketClient) or its packet writers, so
// a different UI, or a test, needs only these functions. Each sends the packet of the same name with the same
// arguments; Dotnet/PacketFunctions_ClientToServer.h and PacketFunctions_ConnectServer.h say what each one does.
// Like the calls they replace, they need the connection to exist; HasConnection says whether it does.
namespace Network::GameServer
{
// The client has a game server connection to send to.
[[nodiscard]] bool HasConnection();

void SendAddMasterSkillPoint(std::uint16_t skillId);
void SendAvailableQuestsRequest();
void SendBloodCastleEnterRequest(std::uint8_t castleLevel, std::uint8_t ticketItemInventoryIndex);
void SendBuyItemFromNpcRequest(std::uint8_t itemSlot);
void SendCashShopItemBuyRequest(std::uint32_t packageMainIndex, std::uint32_t category, std::uint32_t productMainIndex,
                                std::uint16_t itemIndex, std::uint32_t coinIndex, std::uint8_t mileageFlag);
void SendCashShopItemGiftRequest(std::uint32_t packageMainIndex, std::uint32_t category, std::uint32_t productMainIndex,
                                 std::uint16_t itemIndex, std::uint32_t coinIndex, std::uint8_t mileageFlag,
                                 const char16_t* giftReceiverName, const char16_t* giftText);
void SendCashShopOpenState(std::uint8_t isClosed);
void SendCashShopPointInfoRequest();
void SendCashShopStorageItemConsumeRequest(std::uint32_t baseItemCode, std::uint32_t mainItemCode,
                                           std::uint16_t itemIndex, std::uint8_t productType);
void SendCashShopStorageListRequest(std::uint32_t pageIndex, std::uint8_t inventoryType);
void SendCastleGuildCommand(std::uint8_t team, std::uint8_t positionX, std::uint8_t positionY,
                            CastleSiegeGuildCommandType command);
void SendCastleOwnerListRequest();
void SendCastleSiegeGateListRequest();
void SendCastleSiegeHuntingZoneEnterRequest(std::uint32_t money);
void SendCastleSiegeHuntingZoneEntranceSetting(std::uint8_t isPublic);
void SendCastleSiegeMarkRegistration(std::uint8_t itemIndex);
void SendCastleSiegeRegisteredGuildsListRequest();
void SendCastleSiegeRegistrationRequest();
void SendCastleSiegeRegistrationStateRequest();
void SendCastleSiegeStatueListRequest();
void SendCastleSiegeTaxChangeRequest(CastleSiegeTaxType taxType, std::uint32_t taxValue);
void SendCastleSiegeTaxInfoRequest();
void SendCastleSiegeUnregisterRequest(std::uint8_t isGivingUp = true);
void SendChaosMachineMixRequest(ChaosMachineMixType mixType, std::uint8_t socketSlot);
void SendChatRoomCreateRequest(const char16_t* friendName);
void SendChatRoomInvitationRequest(const char16_t* friendName, std::uint16_t roomId, std::uint32_t requestId);
void SendCloseNpcRequest();
void SendCraftingDialogCloseRequest();
void SendCreateCharacter(const char16_t* name, CharacterClassNumber class_);
void SendCrywolfChaosRateBenefitRequest();
void SendDeleteCharacter(const char16_t* name, const char16_t* securityCode);
void SendDevilSquareEnterRequest(std::uint8_t squareLevel, std::uint8_t ticketItemInventoryIndex);
void SendDoppelgangerEnterRequest(std::uint8_t ticketItemSlot);
void SendDropItemRequest(std::uint8_t targetX, std::uint8_t targetY, std::uint8_t itemSlot);
void SendDuelChannelJoinRequest(std::uint8_t channelId);
void SendDuelChannelQuitRequest(std::uint8_t channelId);
void SendDuelStartRequest(std::uint16_t playerId, const char16_t* playerName);
void SendDuelStopRequest();
void SendEnterEmpireGuardianEvent(std::uint8_t itemSlot = 1);
void SendEnterMarketPlaceRequest();
void SendEventChipExitDialog();
void SendEventChipRegistrationRequest(std::uint8_t type, std::uint8_t itemIndex);
void SendFireCatapultRequest(std::uint16_t catapultId, std::uint8_t targetAreaIndex);
void SendFriendAddResponse(std::uint8_t accepted, const char16_t* friendRequesterName);
void SendFriendDelete(const char16_t* friendName);
void SendFriendListRequest();
void SendGensJoinRequest(GensType gensType);
void SendGensLeaveRequest();
void SendGensRankingRequest();
void SendGensRewardRequest(GensType gensType);
void SendGuildCreateRequest(const char16_t* guildName, const std::uint8_t* guildEmblem,
                            std::uint32_t guildEmblemByteLength);
void SendGuildJoinRequest(std::uint16_t guildMasterPlayerId);
void SendGuildKickPlayerRequest(const char16_t* playerName, const char16_t* securityCode);
void SendGuildListRequest();
void SendGuildMasterAnswer(std::uint8_t showCreationDialog);
void SendGuildRelationshipChangeRequest(GuildRelationshipType relationshipType, GuildRequestType requestType,
                                        std::uint16_t targetPlayerId);
void SendGuildRelationshipChangeResponse(GuildRelationshipType relationshipType, GuildRequestType requestType,
                                         std::uint8_t response, std::uint16_t targetPlayerId);
void SendGuildRoleAssignRequest(std::uint32_t role, const char16_t* playerName, std::uint8_t type = 1);
void SendIllusionTempleEnterRequest(std::uint8_t mapNumber, std::uint8_t itemSlot);
void SendIllusionTempleRewardRequest();
void SendIllusionTempleSkillRequest(std::uint16_t skillNumber, std::uint16_t targetObjectIndex, std::uint8_t distance);
void SendIncreaseCharacterStatPoint(CharacterStatAttribute statType);
void SendInventoryRequest();
void SendKanturuEnterRequest();
void SendKanturuInfoRequest();
void SendLegacyQuestStateSetRequest(std::uint8_t questNumber, LegacyQuestState newState);
void SendLetterDeleteRequest(std::uint16_t letterIndex);
void SendLetterReadRequest(std::uint16_t letterIndex);
void SendLetterSendRequest(std::uint32_t letterId, const char16_t* receiver, const char16_t* title,
                           std::uint8_t rotation, std::uint8_t animation, std::uint16_t messageLength,
                           const char16_t* message);
void SendLogOut(LogOutType type);
void SendLogin(const wchar_t* username, const wchar_t* password, const std::uint8_t* clientVersion,
               const std::uint8_t* clientSerial);
void SendLuckyCoinCountRequest();
void SendLuckyCoinExchangeRequest(std::uint32_t coinCount);
void SendLuckyCoinRegistrationRequest();
void SendLuckyNumberRequest(const char16_t* serial1, const char16_t* serial2, const char16_t* serial3);
void SendMagicEffectCancelRequest(std::uint16_t skillId, std::uint16_t playerId);
void SendMiniGameEventCountRequest(MiniGameType miniGame);
void SendMiniGameOpeningStateRequest(MiniGameType eventType, std::uint8_t eventLevel);
void SendNpcBuffRequest();
void SendPartyInviteRequest(std::uint16_t targetPlayerId);
void SendPartyListRequest();
void SendPartyPlayerKickRequest(std::uint8_t playerIndex);
void SendPetInfoRequest(PetType pet, StorageType storage, std::uint8_t itemSlot);
void SendPlayerShopClose();
void SendPlayerShopItemBuyRequest(std::uint16_t playerId, const char16_t* playerName, std::uint8_t itemSlot);
void SendPlayerShopItemListRequest(std::uint16_t playerId, const char16_t* playerName);
void SendPlayerShopOpen(const char16_t* storeName);
void SendPlayerShopSetItemPrice(std::uint8_t itemSlot, std::uint32_t price);
void SendPlayerShopSetItemPriceExtended(std::uint32_t moneyPrice, std::uint16_t priceItemType,
                                        std::uint16_t requiredItemAmount, std::uint8_t itemSlot);
void SendPublicChatMessage(const char16_t* character, const char16_t* message);
void SendQuestCancelRequest(std::uint16_t questNumber, std::uint16_t questGroup);
void SendQuestClientActionRequest(std::uint16_t questNumber, std::uint16_t questGroup);
void SendQuestCompletionRequest(std::uint16_t questNumber, std::uint16_t questGroup);
void SendQuestProceedRequest(std::uint16_t questNumber, std::uint16_t questGroup, QuestProceedAction proceedAction);
void SendQuestSelectRequest(std::uint16_t questNumber, std::uint16_t questGroup, std::uint8_t selectedTextIndex);
void SendQuestStateRequest(std::uint16_t questNumber, std::uint16_t questGroup);
void SendRemoveAllianceGuildRequest(const char16_t* guildName);
void SendRemoveVaultPin(const char16_t* password);
void SendRequestAllianceList();
void SendResetCharacterPointRequest();
void SendSellItemToNpcRequest(std::uint8_t itemSlot);
void SendSetFriendOnlineState(std::uint8_t onlineState);
void SendSetTradeMoney(std::uint32_t amount);
void SendSetVaultPin(std::uint16_t pin, const char16_t* password);
void SendTalkToNpcRequest(std::uint16_t npcId);
void SendTradeButtonStateChange(TradeButtonState newState);
void SendTradeCancel();
void SendTradeRequest(std::uint16_t playerId);
void SendTradeRequestResponse(std::uint8_t tradeAccepted);
void SendUnlockVault(std::uint16_t pin, const char16_t* password);
void SendVaultClosed();
void SendVaultMoveMoneyRequest(VaultMoneyMoveDirection direction, std::uint32_t amount);
void SendWarpCommandRequest(std::uint32_t commandKey, std::uint16_t warpInfoIndex);
void SendWhisperMessage(const char16_t* receiverName, const char16_t* message);
} // namespace Network::GameServer

namespace Network::ConnectServer
{
void SendConnectionInfoRequest(std::uint16_t serverId);
} // namespace Network::ConnectServer
