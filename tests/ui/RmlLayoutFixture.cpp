#include "stdafx.h"
#include <doctest.h>
#include "RmlLayoutFixture.h"
#include "Data/GameConfig/GameConfig.h"
#include "UI/RmlBridge/RmlScaleInputs.h"
#include "Core/Scaling/UITransform.h"
#include <fstream>
#include <regex>
#include <sstream>

namespace UI::Tests
{
std::string ReadFile(const std::filesystem::path& path)
{
    std::ifstream file(path, std::ios::binary);
    CAPTURE(path.generic_string());
    REQUIRE(file.is_open());
    std::ostringstream contents;
    contents << file.rdbuf();
    return contents.str();
}

// The theme's folder, then its base theme's (theme.ini's Base=, as classic builds on legacy), then the
// shared folder: the first that has `file`, as the game's theme file lookup.
std::filesystem::path ThemedPath(const std::string& theme, const std::string& file)
{
    const std::filesystem::path root = MU_RMLUI_DIR;
    // A theme builds on a few others at most; the cap stops a Base= cycle.
    constexpr int MaxThemeDepth = 8;
    std::string current = theme;
    for (int depth = 0; depth < MaxThemeDepth && !current.empty(); ++depth)
    {
        const auto folder = root / "themes" / current;
        if (std::filesystem::exists(folder / file))
            return folder / file;
        std::ifstream ini(folder / "theme.ini");
        std::string line;
        current.clear();
        while (std::getline(ini, line))
        {
            if (line.rfind("Base=", 0) == 0)
            {
                current = line.substr(5);
                current.erase(current.find_last_not_of(" \t\r") + 1);
                break;
            }
        }
    }
    return root / file;
}

std::string AssetMarkup(const std::string& theme, const std::string& name, bool keepBindings)
{
    const auto path = ThemedPath(theme, name + ".rml");
    // Supply state directly to the real DOM without registering the game's networked models.
    const std::regex bindings(R"(\sdata-(?:model|for|if|class-[\w-]+|style-[\w-]+|attr-[\w-]+|event-[\w-]+)="[^"]*")");
    std::string markup = ReadFile(path);
    if (!keepBindings)
    {
        markup = std::regex_replace(markup, bindings, "");
        markup = std::regex_replace(markup, std::regex(R"(\{\{[^}]*\}\})"), "");
    }
    // Stylesheets and templates (window_shell.rml) resolve by absolute path.
    const std::regex links(R"rcss(href="([^"]+\.(?:rcss|rml))")rcss");
    std::string resolved;
    size_t end = 0;
    for (auto it = std::sregex_iterator(markup.begin(), markup.end(), links); it != std::sregex_iterator(); ++it)
    {
        const auto linked = ThemedPath(theme, (*it)[1].str());
        resolved.append(markup, end, static_cast<size_t>(it->position()) - end);
        resolved += "href=\"" + linked.generic_string() + "\"";
        end = static_cast<size_t>(it->position() + it->length());
    }
    resolved.append(markup, end, std::string::npos);
    return resolved;
}

RmlLayoutFixture::RmlLayoutFixture()
    : m_PreviousPercent(GameConfig::GetInstance().GetUIScalePercent()),
      m_PreviousContentScale(UI::Scaling::GetWindowContentScale())
{
    Rml::SetRenderInterface(&m_Renderer);
    Rml::SetSystemInterface(&m_System);
    Rml::SetFileInterface(&m_Files);
    REQUIRE(Rml::Initialise());
    const std::string fonts = MU_FONT_DIR;
    REQUIRE(Rml::LoadFontFace(fonts + "/LiberationSans-Regular.ttf", true));
    REQUIRE(Rml::LoadFontFace(fonts + "/LiberationSans-Bold.ttf"));
    REQUIRE(Rml::LoadFontFace(fonts + "/DejaVuSans.ttf"));
    REQUIRE(Rml::LoadFontFace(fonts + "/DejaVuSans-Bold.ttf"));
    context = Rml::CreateContext("layout-fixture", {1280, 720});
    REQUIRE(context != nullptr);
}

RmlLayoutFixture::~RmlLayoutFixture()
{
    Rml::Shutdown();
    Rml::SetFileInterface(nullptr);
    Rml::SetSystemInterface(nullptr);
    Rml::SetRenderInterface(nullptr);
    GameConfig::GetInstance().SetUIScalePercent(m_PreviousPercent);
    UI::Scaling::SetWindowContentScale(m_PreviousContentScale);
}

void RmlLayoutFixture::Configure(Rml::Vector2i viewport, int percent, float contentScale)
{
    GameConfig::GetInstance().SetUIScalePercent(percent);
    UI::Scaling::SetWindowContentScale(contentScale);
    context->SetDimensions(viewport);
    context->SetDensityIndependentPixelRatio(UI::Scaling::CompanionRatio(viewport.x, viewport.y));
    UI::RmlBridge::ApplyScaleInputs(context);
}

Rml::ElementDocument* RmlLayoutFixture::Load(const std::string& theme, const std::string& name)
{
    return LoadMarkup(AssetMarkup(theme, name));
}

Rml::ElementDocument* RmlLayoutFixture::LoadMarkup(const std::string& markup)
{
    auto* document = context->LoadDocumentFromMemory(markup);
    REQUIRE(document != nullptr);
    document->Show();
    Refresh();
    return document;
}

void RmlLayoutFixture::Refresh() { context->Update(); context->Render(); }

} // namespace UI::Tests
