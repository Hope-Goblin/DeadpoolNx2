#pragma once
#include <cstdint>

namespace deadpool {
// The game's pictures of the Xbox 360's buttons become the Switch's (deadpool_button_pictures). 'blocks': the top level
// of a 16-byte-a-block texture, just written for the GPU, 'pitch' bytes a row of blocks.
void ReplaceButtonPicture(uint8_t *blocks, uint32_t blocks_w, uint32_t blocks_h, uint32_t pitch);
}  // namespace deadpool
