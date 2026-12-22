#pragma once

#include "Data/DataHandler/ItemData/ItemJsonStorage.h"

#include <filesystem>

// The shipped client data as the game reads it: relative to the client folder, through the content and its mounts
// (docs/content-access.md, "Mounts"), so a mount's copy of a table counts as the game counts it. Content a test has
// opened over the client folder (ClientDataScope with MU_TEST_CONTENT=storage) reads the same.
namespace ShippedContent
{
inline std::filesystem::path ClientFolder()
{
    return std::filesystem::path(MU_TEST_DATA_DIR).parent_path();
}

// Works in the client folder while it lives, then goes back to the working directory it found.
class InClientFolder
{
public:
    InClientFolder() : m_previous(std::filesystem::current_path())
    {
        std::filesystem::current_path(ClientFolder());
    }
    ~InClientFolder()
    {
        std::filesystem::current_path(m_previous);
    }
    InClientFolder(const InClientFolder&) = delete;
    InClientFolder& operator=(const InClientFolder&) = delete;

private:
    std::filesystem::path m_previous;
};

inline Data::Items::ItemDataLoadResult Items()
{
    const InClientFolder client;
    return Data::Items::LoadItemDataDirectory(Data::Items::GetItemDataDirectory());
}

inline Data::Items::ItemModelDataLoadResult ItemModels()
{
    const InClientFolder client;
    return Data::Items::LoadItemModelDataDirectory(Data::Items::GetItemModelDataDirectory());
}
} // namespace ShippedContent
