#include "doctest.h"

#include "SystemTestWorld.h"

#include "Render/Effects/Systems/GameSystems.h"

#include <string>

using namespace Render::Effects::Systems;
using SystemTest::Source;

namespace
{
const std::string Puff = R"("emitters": [{"name": "puff", "capacity": 1, "spawn": [{"module": "burst", "count": 1}],
    "initialize": [{"module": "lifetime", "value": {"frames": 100}}]}])";
} // namespace

TEST_CASE("Loading the game's systems again replaces them, and a wrong file leaves them as they were "
          "[effects][systems]")
{
    std::string error;
    REQUIRE(LoadGameSystems({Source("test.puff", Puff)}, std::nullopt, {}, error));
    REQUIRE(SpawnGameSystem("test.puff", {}));
    CHECK(GameSystemWorld().InstanceCount() == 1);

    // A file that does not read: nothing changes, the playing system goes on.
    CHECK_FALSE(LoadGameSystems({Source("test.puff", R"("emitters": [{"name": "puff", "capacity": "many"}])")},
                                std::nullopt, {}, error));
    CHECK_FALSE(error.empty());
    CHECK(GameSystemWorld().InstanceCount() == 1);
    CHECK(GameSystemWorld().Find("test.puff") != nullptr);

    // The new files: the playing systems stop, the new ones play from now on.
    REQUIRE(LoadGameSystems({Source("test.spark", Puff)}, std::nullopt, {}, error));
    CHECK(GameSystemWorld().InstanceCount() == 0);
    CHECK(GameSystemWorld().Find("test.puff") == nullptr);
    CHECK(SpawnGameSystem("test.spark", {}));
    GameSystemWorld().Clear();
}
