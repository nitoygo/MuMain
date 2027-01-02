#pragma once

#include "Core/Globals/_struct.h"

// A place for a short line on a party member's card (where the member is, say), for servers which want more on the
// party list than name and health, without editing the list itself.
namespace UI::Party::List
{
// Returns the line for this member, or null when this layer has nothing to say. The text must stay valid after the
// call. Called every frame the list shows, so it must be cheap.
using CardNoteLayer = const wchar_t* (*)(const PARTY_t& member);

// Layers are asked in the order they were added; the first line wins. Returns the number to remove it with.
int AddCardNoteLayer(CardNoteLayer layer);
void RemoveCardNoteLayer(int id);

// The first layer's line for this member, or null.
const wchar_t* FindLayerCardNote(const PARTY_t& member);
} // namespace UI::Party::List
