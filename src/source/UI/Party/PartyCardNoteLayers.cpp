#include "stdafx.h"

#include "UI/Party/PartyCardNoteLayers.h"

#include <utility>
#include <vector>

namespace UI::Party::List
{
namespace
{
using Entry = std::pair<int, CardNoteLayer>;

// Filled by static initialisers of other files, so it is made on first use.
std::vector<Entry>& Layers()
{
    static std::vector<Entry> layers;
    return layers;
}
} // namespace

int AddCardNoteLayer(CardNoteLayer layer)
{
    static int lastId = 0;
    Layers().emplace_back(++lastId, layer);
    return lastId;
}

void RemoveCardNoteLayer(int id)
{
    std::erase_if(Layers(), [id](const Entry& entry) { return entry.first == id; });
}

const wchar_t* FindLayerCardNote(const PARTY_t& member)
{
    for (const auto& [id, layer] : Layers())
    {
        if (layer == nullptr)
            continue;
        if (const wchar_t* note = layer(member))
            return note;
    }
    return nullptr;
}
} // namespace UI::Party::List
