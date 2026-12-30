#pragma once

#include "runtime/ps2_game_extensions.h"

#include <memory>

// Draws the dialogue text from a sheet of the player's choosing. The game puts the letters of each line together into a
// texture of its own, so no texture pack file name lasts. One sheet holds every letter instead:
//   textures/SLUS-21262/replacements/dialogue-1dd7e571c135dd2c.png
//       16 letters a row, 9 rows, any whole multiple of 512x288
// With texture dumping on, the letters seen are written to the same name under dumps/.
std::shared_ptr<GSTextureProvider> radiataDialogueFont();
