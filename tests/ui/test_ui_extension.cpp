#include <doctest.h>

#include "UI/Core/UiExtension.h"
#include "UI/RmlBridge/RmlStackingOrder.h"

#include <RmlUi/Core.h>

#include <array>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace
{
// Takes away what it is told to and records every notification, prefixed with its name.
class RecordingExtension final : public mu::ui::UiExtension
{
public:
    RecordingExtension(std::string name, std::vector<std::string>& log) : m_name(std::move(name)), m_log(log) {}

    bool secondaryButton = true;
    bool hints = true;
    bool monsterName = true;
    bool focusesLogin = true;
    std::span<const UI::RmlBridge::DocumentPlacement> placements;

    void AdjustPointerCapabilities(mu::ui::PointerCapabilities& capabilities) const override
    {
        capabilities.secondaryButton = capabilities.secondaryButton && secondaryButton;
    }
    [[nodiscard]] bool ShowsHoverHints() const override
    {
        return hints;
    }
    [[nodiscard]] bool ShowsSelectedMonsterName() const override
    {
        return monsterName;
    }
    [[nodiscard]] bool FocusesFilledInLogin() const override
    {
        return focusesLogin;
    }
    [[nodiscard]] std::span<const UI::RmlBridge::DocumentPlacement> DocumentPlacements() const override
    {
        return placements;
    }
    void OnWindowSystemCreated() override
    {
        m_log.push_back(m_name + ":created");
    }
    void OnWindowSystemReleased() override
    {
        m_log.push_back(m_name + ":released");
    }
    void SyncHudVisibility(bool sceneAllowsShow) override
    {
        m_log.push_back(m_name + (sceneAllowsShow ? ":hud-shown" : ":hud-hidden"));
    }
    void BeforeUpdate(Rml::Context& context) override
    {
        m_log.push_back(m_name + ":before-update:" + context.GetName());
    }
    void OnGameFeedback(const mu::ui::GameFeedback& feedback) override
    {
        m_log.push_back(m_name + ":feedback:" + std::to_string(static_cast<int>(feedback.kind)) +
                        (feedback.allItems ? ":all" : "") + ":" + std::to_string(feedback.previousDurability) + "->" +
                        std::to_string(feedback.durability) + (feedback.causedByUse ? ":use" : ""));
    }

private:
    std::string m_name;
    std::vector<std::string>& m_log;
};

// Leaves no extension registered for the next test.
struct Unregister
{
    std::vector<mu::ui::UiExtension*> extensions;
    ~Unregister()
    {
        for (mu::ui::UiExtension* extension : extensions)
        {
            mu::ui::UnregisterUiExtension(extension);
        }
    }
};

// Draws nothing: the tests only hand a context to the extensions.
struct NullRenderer final : Rml::RenderInterface
{
    Rml::CompiledGeometryHandle CompileGeometry(Rml::Span<const Rml::Vertex>, Rml::Span<const int>) override
    {
        return 1;
    }
    void RenderGeometry(Rml::CompiledGeometryHandle, Rml::Vector2f, Rml::TextureHandle) override {}
    void ReleaseGeometry(Rml::CompiledGeometryHandle) override {}
    Rml::TextureHandle LoadTexture(Rml::Vector2i&, const Rml::String&) override
    {
        return 0;
    }
    Rml::TextureHandle GenerateTexture(Rml::Span<const Rml::byte>, Rml::Vector2i) override
    {
        return 1;
    }
    void ReleaseTexture(Rml::TextureHandle) override {}
    void EnableScissorRegion(bool) override {}
    void SetScissorRegion(Rml::Rectanglei) override {}
};

using UI::RmlBridge::DocumentPlacement;
using UI::RmlBridge::DocumentScene;
} // namespace

TEST_CASE("without UI extensions the UI keeps a mouse's behaviour [ui][ui_extension]")
{
    CHECK(mu::ui::UiExtensions().empty());
    CHECK(mu::ui::PointerCapabilitiesFor(mu::ui::UiExtensions()).secondaryButton);
    CHECK(mu::ui::ShowsHoverHintsFor(mu::ui::UiExtensions()));
    CHECK(mu::ui::ShowsSelectedMonsterNameFor(mu::ui::UiExtensions()));
    CHECK(mu::ui::FocusesFilledInLoginFor(mu::ui::UiExtensions()));
    CHECK(mu::ui::ExtensionPlacementFor("main_frame.rml", mu::ui::UiExtensions()) == nullptr);
    mu::ui::NotifyWindowSystemCreated();
    mu::ui::NotifyHudVisibility(true);
    mu::ui::NotifyWindowSystemReleased();
}

TEST_CASE("UI extensions run by order, then registration, and register once [ui][ui_extension]")
{
    std::vector<std::string> log;
    RecordingExtension late("late", log);
    RecordingExtension first("first", log);
    RecordingExtension second("second", log);
    Unregister unregister{{&late, &first, &second}};
    mu::ui::RegisterUiExtension(&late, 5);
    mu::ui::RegisterUiExtension(&first);
    mu::ui::RegisterUiExtension(&second);
    mu::ui::RegisterUiExtension(&first);
    mu::ui::RegisterUiExtension(nullptr);
    REQUIRE(mu::ui::UiExtensions().size() == 3);

    mu::ui::NotifyWindowSystemCreated();
    mu::ui::NotifyHudVisibility(false);
    mu::ui::NotifyWindowSystemReleased();
    CHECK(log == std::vector<std::string>{"first:created", "second:created", "late:created", "first:hud-hidden",
                                          "second:hud-hidden", "late:hud-hidden", "first:released", "second:released",
                                          "late:released"});

    mu::ui::UnregisterUiExtension(&second);
    log.clear();
    mu::ui::NotifyHudVisibility(true);
    CHECK(log == std::vector<std::string>{"first:hud-shown", "late:hud-shown"});
}

TEST_CASE("each UI extension can take the right button and hover hints away [ui][ui_extension]")
{
    std::vector<std::string> log;
    RecordingExtension keepsAll("keepsAll", log);
    RecordingExtension noRightButton("noRightButton", log);
    noRightButton.secondaryButton = false;
    Unregister unregister{{&keepsAll, &noRightButton}};
    mu::ui::RegisterUiExtension(&keepsAll);
    CHECK(mu::ui::PointerCapabilitiesFor(mu::ui::UiExtensions()).secondaryButton);
    mu::ui::RegisterUiExtension(&noRightButton);
    CHECK_FALSE(mu::ui::PointerCapabilitiesFor(mu::ui::UiExtensions()).secondaryButton);

    CHECK(mu::ui::ShowsHoverHintsFor(mu::ui::UiExtensions()));
    keepsAll.hints = false;
    CHECK_FALSE(mu::ui::ShowsHoverHintsFor(mu::ui::UiExtensions()));
}

TEST_CASE("any UI extension can leave the selected monster's name out [ui][ui_extension]")
{
    std::vector<std::string> log;
    RecordingExtension keeps("keeps", log);
    RecordingExtension drawsItsOwn("drawsItsOwn", log);
    Unregister unregister{{&keeps, &drawsItsOwn}};
    mu::ui::RegisterUiExtension(&keeps);
    mu::ui::RegisterUiExtension(&drawsItsOwn);
    CHECK(mu::ui::ShowsSelectedMonsterNameFor(mu::ui::UiExtensions()));
    drawsItsOwn.monsterName = false;
    CHECK_FALSE(mu::ui::ShowsSelectedMonsterNameFor(mu::ui::UiExtensions()));
    // Asked every frame: saying yes again brings it back.
    drawsItsOwn.monsterName = true;
    CHECK(mu::ui::ShowsSelectedMonsterNameFor(mu::ui::UiExtensions()));
}

TEST_CASE("any UI extension can keep a filled-in login window off its fields [ui][ui_extension]")
{
    std::vector<std::string> log;
    RecordingExtension keeps("keeps", log);
    RecordingExtension onScreenKeyboard("onScreenKeyboard", log);
    Unregister unregister{{&keeps, &onScreenKeyboard}};
    mu::ui::RegisterUiExtension(&keeps);
    mu::ui::RegisterUiExtension(&onScreenKeyboard);
    CHECK(mu::ui::FocusesFilledInLoginFor(mu::ui::UiExtensions()));
    onScreenKeyboard.focusesLogin = false;
    CHECK_FALSE(mu::ui::FocusesFilledInLoginFor(mu::ui::UiExtensions()));
}

TEST_CASE("UI extensions hear the game's feedback in order, with its fields [ui][ui_extension]")
{
    using Kind = mu::ui::GameFeedback::Kind;
    // Without extensions nothing listens.
    mu::ui::NotifyGameFeedback({.kind = Kind::SkillAdded});

    std::vector<std::string> log;
    RecordingExtension early("early", log);
    RecordingExtension late("late", log);
    Unregister unregister{{&early, &late}};
    mu::ui::RegisterUiExtension(&late, 5);
    mu::ui::RegisterUiExtension(&early);
    mu::ui::NotifyGameFeedback({.kind = Kind::RepairRequested, .allItems = true});
    mu::ui::NotifyGameFeedback(
        {.kind = Kind::DurabilityChanged, .previousDurability = 3, .durability = 40, .causedByUse = true});
    const std::string repair = std::to_string(static_cast<int>(Kind::RepairRequested));
    const std::string durability = std::to_string(static_cast<int>(Kind::DurabilityChanged));
    CHECK(log == std::vector<std::string>{"early:feedback:" + repair + ":all:0->0", "late:feedback:" + repair + ":all:0->0",
                                          "early:feedback:" + durability + ":3->40:use",
                                          "late:feedback:" + durability + ":3->40:use"});
}

TEST_CASE("a UI extension's documents get its placements, the UI's own keep theirs [ui][ui_extension]")
{
    static constexpr std::array<DocumentPlacement, 2> kPlacements{{
        {"extension_panel.rml", 10.62f, DocumentScene::Main},
        // Already in the UI's table: the extension cannot move it.
        {"main_frame.rml", 1.0f, DocumentScene::Any},
    }};
    const std::optional<float> mainFrameDepth = UI::RmlBridge::StackingDepthForDocument("main_frame.rml");
    REQUIRE(mainFrameDepth.has_value());
    CHECK_FALSE(UI::RmlBridge::StackingDepthForDocument("extension_panel.rml").has_value());

    std::vector<std::string> log;
    RecordingExtension extension("extension", log);
    extension.placements = kPlacements;
    {
        Unregister unregister{{&extension}};
        mu::ui::RegisterUiExtension(&extension);
        CHECK(UI::RmlBridge::StackingDepthForDocument("extension_panel.rml").value_or(0.0f) == doctest::Approx(10.62f));
        CHECK(UI::RmlBridge::SceneForDocument("extension_panel.rml") == DocumentScene::Main);
        CHECK(UI::RmlBridge::StackingDepthForDocument("main_frame.rml") == mainFrameDepth);
    }
    CHECK_FALSE(UI::RmlBridge::StackingDepthForDocument("extension_panel.rml").has_value());
}

TEST_CASE("UI extensions get the context before each update, in order [ui][ui_extension]")
{
    NullRenderer renderer;
    REQUIRE(Rml::Initialise());
    // Shut down however the case ends, so a failed REQUIRE leaves RmlUi as it found it.
    struct ShutdownRml
    {
        ~ShutdownRml()
        {
            Rml::Shutdown();
        }
    } shutdownRml;
    Rml::Context* context = Rml::CreateContext("game", {64, 64}, &renderer);
    REQUIRE(context != nullptr);
    std::vector<std::string> log;
    RecordingExtension late("late", log);
    RecordingExtension first("first", log);
    {
        Unregister unregister{{&late, &first}};
        mu::ui::RegisterUiExtension(&late, 5);
        mu::ui::RegisterUiExtension(&first);
        mu::ui::NotifyBeforeUpdate(*context);
        CHECK(log == std::vector<std::string>{"first:before-update:game", "late:before-update:game"});
    }
    // None registered: nothing is called.
    log.clear();
    mu::ui::NotifyBeforeUpdate(*context);
    CHECK(log.empty());
}
