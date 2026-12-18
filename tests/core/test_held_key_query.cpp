#include "doctest.h"

#include "Core/Input/KeyState.h"

namespace
{
bool HoldsQ(int virtualKey)
{
    return virtualKey == 'Q';
}

// Removes the query whatever the test's checks did.
struct ResetHeldKeyQuery
{
    ~ResetHeldKeyQuery()
    {
        Core::Input::SetHeldKeyQuery(nullptr);
    }
};
} // namespace

TEST_CASE("a held-key query makes IsKeyDown count its keys as down, and only them [core][key-state]")
{
    ResetHeldKeyQuery reset;
    CHECK_FALSE(Core::Input::IsKeyDown('Q'));

    Core::Input::SetHeldKeyQuery(HoldsQ);
    CHECK(Core::Input::IsKeyDown('Q'));
    CHECK_FALSE(Core::Input::IsKeyDown('W'));

    Core::Input::SetHeldKeyQuery(nullptr);
    CHECK_FALSE(Core::Input::IsKeyDown('Q'));
}
