#include "Data/GameConfig/PlayOptions.h"

namespace Data::Config
{
PlayOptions& CurrentPlayOptions()
{
    static PlayOptions options;
    return options;
}
} // namespace Data::Config
