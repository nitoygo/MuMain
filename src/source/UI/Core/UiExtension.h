#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "UI/RmlBridge/RmlStackingOrder.h"

namespace Rml
{
class Context;
}

// A platform's or feature's UI behaviour kept out of the UI's own code: the UI asks every registered
// extension, in order, at fixed points. With none registered (the default) the UI behaves as before.
// An extension registers itself once at startup from its own source file (a static registrar;
// MuClient links as a whole archive, so the file is kept). The UI's counterpart of
// mu::FrameExtension (Render/Renderer/FrameExtension.h).
namespace mu::ui
{
// What the pointing device can do, fixed while the extension is registered. A mouse can do everything; extensions
// only take capabilities away. Whether hover hints show is asked per frame instead (UiExtension::ShowsHoverHints).
struct PointerCapabilities
{
    // A right button exists, so right-click actions need no other way in.
    bool secondaryButton = true;
};

// An answer to something the player did, for an extension that adds feedback of its own (a vibration, say). The game's
// own sounds and messages stay as they are. Only the fields a kind's comment names are set.
struct GameFeedback
{
    enum class Kind : std::uint8_t
    {
        // A player was clicked as the target of a command of the command window (trade, party, duel, ...); the
        // command itself may still be refused.
        CommandReachedPlayer,
        // The player asked for a repair: of one item, or of all with `allItems`. Not sent for the MU Helper's own.
        RepairRequested,
        // The server's repair answer with the money left (0x34).
        RepairAnswered,
        // The server set an item's durability (0x2A): `previousDurability`, `durability` and `causedByUse`.
        DurabilityChanged,
        // The player used an item that teaches a skill, and the client sent the request to learn it.
        SkillItemSent,
        // The client finished handling the use of an item that teaches a skill, whether it sent the request or not.
        SkillItemChecked,
        // The server added a skill to the hero's list (0xF3 0x11 with 0xFE).
        SkillAdded,
        // The server refused the use of an item (0x26 0xFD).
        ItemUseRefused,
    };

    Kind kind = Kind::CommandReachedPlayer;
    bool allItems = false;
    int previousDurability = 0;
    int durability = 0;
    bool causedByUse = false;
};

class UiExtension
{
public:
    virtual ~UiExtension() = default;

    // Narrows what the pointer can do; starts as a mouse's.
    virtual void AdjustPointerCapabilities(PointerCapabilities& /*capabilities*/) const {}
    // Whether hovered elements show their hints this frame (UI::RmlBridge::DocumentHints::Update). False from any
    // extension hides them. Asked every frame.
    [[nodiscard]] virtual bool ShowsHoverHints() const
    {
        return true;
    }
    // Whether the selected monster's name and health bar show at the top of the screen (CNameWindow::RenderName).
    // False from any extension leaves them out, for an extension that shows the target itself. Asked every frame.
    [[nodiscard]] virtual bool ShowsSelectedMonsterName() const
    {
        return true;
    }
    // Whether the login window puts the caret in a field when the login and the password are both filled in (saved),
    // as a keyboard needs. False from any extension leaves it in none, for a platform whose focused field raises an
    // on-screen keyboard over the window; a click on a field still focuses it. Asked when the window shows.
    [[nodiscard]] virtual bool FocusesFilledInLogin() const
    {
        return true;
    }
    // The RmlUi context exists and the UI's own listeners are installed: the extension adds its own. Called once
    // per context.
    virtual void OnContextReady(Rml::Context& /*context*/) {}
    // Just before that context is destroyed: the extension drops what it added.
    virtual void OnContextReleasing(Rml::Context& /*context*/) {}
    // The placements of documents the extension loads. They are looked up after the UI's own table, so they never
    // move a document the UI places itself. Must stay valid while the extension is registered.
    [[nodiscard]] virtual std::span<const UI::RmlBridge::DocumentPlacement> DocumentPlacements() const
    {
        return {};
    }
    // The window system was created / is being released (mu::ui::window::CSystem): windows the extension owns live
    // as long as it.
    virtual void OnWindowSystemCreated() {}
    virtual void OnWindowSystemReleased() {}
    // Once a frame, with whether the scene lets the HUD documents show (CSystem::SyncMainSceneHudVisibility).
    virtual void SyncHudVisibility(bool /*sceneAllowsShow*/) {}
    // Once a frame, just before the RmlUi context updates: the boxes are still those the last frame drew, so the
    // extension can place its documents by the windows on screen (UI::RmlBridge::InstallRuntimeHooks).
    virtual void BeforeUpdate(Rml::Context& /*context*/) {}
    // An answer to something the player did (GameFeedback), as it happens.
    virtual void OnGameFeedback(const GameFeedback& /*feedback*/) {}
};

// Adds an extension; lower order runs first, equal orders in registration order. Not owned; it must outlive the UI's
// use. Registering one twice does nothing. Not from inside a hook: the hooks run over the registered list.
void RegisterUiExtension(UiExtension* extension, int order = 0);
void UnregisterUiExtension(UiExtension* extension);
// The registered extensions, in the order they run.
[[nodiscard]] std::span<UiExtension* const> UiExtensions();

// A mouse's capabilities after each extension's adjustment in order.
[[nodiscard]] PointerCapabilities PointerCapabilitiesFor(std::span<UiExtension* const> extensions);
// Whether hover hints show: true unless an extension says no.
[[nodiscard]] bool ShowsHoverHintsFor(std::span<UiExtension* const> extensions);
// Whether the selected monster's name shows: true unless an extension says no.
[[nodiscard]] bool ShowsSelectedMonsterNameFor(std::span<UiExtension* const> extensions);
// Whether a filled-in login window lands on a field: true unless an extension says no.
[[nodiscard]] bool FocusesFilledInLoginFor(std::span<UiExtension* const> extensions);
// The first placement named `documentName` among the extensions' own, in order; null when none has it.
[[nodiscard]] const UI::RmlBridge::DocumentPlacement* ExtensionPlacementFor(std::string_view documentName,
                                                                            std::span<UiExtension* const> extensions);
// Call the matching hook of every registered extension, in order.
void NotifyContextReady(Rml::Context& context);
void NotifyContextReleasing(Rml::Context& context);
void NotifyWindowSystemCreated();
void NotifyWindowSystemReleased();
void NotifyHudVisibility(bool sceneAllowsShow);
void NotifyBeforeUpdate(Rml::Context& context);
void NotifyGameFeedback(const GameFeedback& feedback);
} // namespace mu::ui
