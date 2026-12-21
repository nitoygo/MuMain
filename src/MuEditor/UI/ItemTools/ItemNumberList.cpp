#include "stdafx.h"

#ifdef _EDITOR

#include "ItemNumberList.h"

#include <charconv>

namespace MuEditor::Items::NumberList
{
namespace
{
bool IsSeparator(char character)
{
    return character == ',' || character == ' ';
}
} // namespace

std::string Format(const std::vector<int>& numbers)
{
    std::string text;
    for (const int number : numbers)
    {
        text += (text.empty() ? "" : ", ") + std::to_string(number);
    }
    return text;
}

std::optional<std::vector<int>> Parse(std::string_view text)
{
    std::vector<int> numbers;
    size_t position = 0;
    while (position < text.size())
    {
        if (IsSeparator(text[position]))
        {
            ++position;
            continue;
        }
        int number = 0;
        const auto [end, error] = std::from_chars(text.data() + position, text.data() + text.size(), number);
        if (error != std::errc{} || number < 0)
        {
            return std::nullopt;
        }
        numbers.push_back(number);
        position = static_cast<size_t>(end - text.data());
    }
    return numbers;
}
std::string FormatMesh(const Data::MeshRef& mesh)
{
    return mesh.IsPart() ? mesh.part : std::to_string(mesh.number);
}

std::string FormatMeshes(const std::vector<Data::MeshRef>& meshes)
{
    std::string text;
    for (const Data::MeshRef& mesh : meshes)
    {
        text += (text.empty() ? "" : ", ") + FormatMesh(mesh);
    }
    return text;
}

std::optional<std::vector<Data::MeshRef>> ParseMeshes(std::string_view text)
{
    std::vector<Data::MeshRef> meshes;
    while (!text.empty())
    {
        const size_t comma = text.find(',');
        std::string_view token = text.substr(0, comma);
        text = comma == std::string_view::npos ? std::string_view{} : text.substr(comma + 1);
        while (!token.empty() && token.front() == ' ')
        {
            token.remove_prefix(1);
        }
        while (!token.empty() && token.back() == ' ')
        {
            token.remove_suffix(1);
        }
        if (token.empty())
        {
            continue;
        }
        // Numbers may still be separated by spaces alone.
        if (token.find_first_not_of("0123456789 -") == std::string_view::npos)
        {
            const std::optional<std::vector<int>> numbers = Parse(token);
            if (!numbers)
            {
                return std::nullopt;
            }
            meshes.insert(meshes.end(), numbers->begin(), numbers->end());
            continue;
        }
        meshes.emplace_back(std::string(token));
    }
    return meshes;
}

std::optional<Data::MeshRef> ParseMesh(std::string_view text)
{
    const std::optional<std::vector<Data::MeshRef>> meshes = ParseMeshes(text);
    if (!meshes || meshes->size() != 1 || (meshes->front().IsPart() && !Data::IsPartName(meshes->front().part)))
    {
        return std::nullopt;
    }
    return meshes->front();
}
} // namespace MuEditor::Items::NumberList

#endif // _EDITOR
