#include "stdafx.h"

#include "Render/Textures/TextureForms.h"

#include "Core/Content/ContentStore.h"

#include <algorithm>
#include <array>
#include <cwctype>
#include <filesystem>

namespace Render::Textures
{
namespace
{
struct FormRule
{
    // The name's extension, and the extension and encoding of each form, the standard one first.
    const wchar_t* asked;
    std::array<std::pair<const wchar_t*, TextureEncoding>, 2> forms;
};

constexpr std::array<FormRule, 2> Rules = {{
    {L"jpg", {{{L"jpg", TextureEncoding::Jpeg}, {L"OZJ", TextureEncoding::MuJpeg}}}},
    {L"tga", {{{L"png", TextureEncoding::Png}, {L"OZT", TextureEncoding::MuTga}}}},
}};

bool SameExtension(std::wstring_view left, std::wstring_view right)
{
    if (left.size() != right.size())
    {
        return false;
    }
    for (std::size_t i = 0; i < left.size(); ++i)
    {
        if (std::towlower(left[i]) != std::towlower(right[i]))
        {
            return false;
        }
    }
    return true;
}

// The name's extension, without its dot; empty without one.
std::wstring_view ExtensionOf(const std::wstring& name)
{
    const std::size_t dot = name.find_last_of(L'.');
    const std::size_t slash = name.find_last_of(L"/\\");
    if (dot == std::wstring::npos || (slash != std::wstring::npos && dot < slash))
    {
        return {};
    }
    return std::wstring_view(name).substr(dot + 1);
}

std::optional<Content::Path> AsContent(const std::wstring& path)
{
    const std::filesystem::path written(path);
    if (!written.is_relative())
    {
        return std::nullopt;
    }
    const std::u8string text = written.generic_u8string();
    return Content::Path::From(std::string_view(reinterpret_cast<const char*>(text.data()), text.size()));
}

std::wstring Wide(const std::string& text)
{
    return std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(text.data()), text.size())).wstring();
}
} // namespace

std::vector<TextureForm> FormsOf(const std::wstring& name)
{
    const std::wstring_view extension = ExtensionOf(name);
    for (const FormRule& rule : Rules)
    {
        if (!SameExtension(extension, rule.asked))
        {
            continue;
        }
        const std::wstring stem = name.substr(0, name.size() - extension.size());
        std::vector<TextureForm> forms;
        for (const auto& [formExtension, encoding] : rule.forms)
        {
            forms.push_back({stem + formExtension, encoding});
        }
        return forms;
    }
    return {};
}

std::vector<std::string> FormNamesOf(std::string_view name)
{
    const std::size_t dot = name.find_last_of('.');
    const std::size_t slash = name.find_last_of("/\\");
    if (dot == std::string_view::npos || (slash != std::string_view::npos && dot < slash))
    {
        return {};
    }
    const std::string_view extension = name.substr(dot + 1);
    for (const FormRule& rule : Rules)
    {
        const std::wstring_view asked = rule.asked;
        const bool same =
            extension.size() == asked.size() &&
            std::equal(extension.begin(), extension.end(), asked.begin(), [](char left, wchar_t right)
                       { return std::towlower(static_cast<unsigned char>(left)) == std::towlower(right); });
        if (!same)
        {
            continue;
        }
        std::vector<std::string> names;
        for (const auto& [formExtension, encoding] : rule.forms)
        {
            const std::wstring_view wide = formExtension;
            names.push_back(std::string(name.substr(0, dot + 1)) + std::string(wide.begin(), wide.end()));
        }
        return names;
    }
    return {};
}

std::optional<TextureEncoding> EncodingOf(const std::wstring& path)
{
    const std::wstring_view extension = ExtensionOf(path);
    for (const FormRule& rule : Rules)
    {
        for (const auto& [formExtension, encoding] : rule.forms)
        {
            if (SameExtension(extension, formExtension))
            {
                return encoding;
            }
        }
    }
    return std::nullopt;
}

std::optional<std::wstring> AskedNameOf(const std::wstring& path)
{
    const std::wstring_view extension = ExtensionOf(path);
    for (const FormRule& rule : Rules)
    {
        for (const auto& [formExtension, encoding] : rule.forms)
        {
            if (SameExtension(extension, formExtension))
            {
                return path.substr(0, path.size() - extension.size()) + rule.asked;
            }
        }
    }
    return std::nullopt;
}

std::vector<TextureForm> StoredCopies(const std::wstring& name)
{
    const std::vector<TextureForm> forms = FormsOf(name);
    std::vector<TextureForm> copies;
    std::vector<std::vector<Content::Layer>> layers;
    for (const TextureForm& form : forms)
    {
        const std::optional<Content::Path> content = AsContent(form.path);
        if (!content)
        {
            if (Content::Probe(form.path) == Content::Found::File)
            {
                copies.push_back(form);
            }
            continue;
        }
        layers.push_back(Content::Layers(*content));
    }
    if (layers.empty())
    {
        return copies;
    }

    // Every form's layers are the same places in the same order: the place read first wins, then the standard form.
    for (std::size_t place = 0; place < layers.front().size(); ++place)
    {
        for (std::size_t form = 0; form < layers.size(); ++form)
        {
            if (place < layers[form].size() && layers[form][place].stored)
            {
                copies.push_back({Wide(layers[form][place].stored->str()), forms[form].encoding});
            }
        }
    }
    return copies;
}
} // namespace Render::Textures
