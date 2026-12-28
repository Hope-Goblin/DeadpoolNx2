// Switch button pictures. Deadpool names a button only by a picture: prompts, quick time events and menus all take theirs
// from two sets of small DXT5 textures (UI_GFxButtonIcons_p, UI_GFxGamepadButtons_p), and the takedown marker, the
// counter prompt and the five controller diagrams of the options have their own. Each is recognised by its content as it
// is uploaded, and ours (drawn by tools/button_pictures.py) is written over it: the installed game stays as it is, and
// no button does anything else than before. The pictures of an action (the counter prompt, the marker, the diagrams'
// list) follow the port's own bindings (kNewBindings, host_path_file.cpp), and do so with "xbox" too.
#include "deadpool_button_pictures.h"

#include <atomic>
#include <cstring>

#include <rex/cvar.h>
#include <rex/logging.h>

#include "deadpool_button_pictures_data.h"

REXCVAR_DEFINE_STRING(deadpool_button_pictures, "switch", "Deadpool/Controls",
                      "The buttons the game shows: \"switch\", or \"xbox\" for the game's own pictures")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DECLARE(bool, input_xbox_layout);

namespace deadpool {
namespace {

// Of a diagram, two rows that hold a label of every language are enough, and quick to read back.
uint64_t Hash(const uint8_t *blocks, uint32_t first_row, uint32_t rows, uint32_t row_bytes, uint32_t pitch) {
  uint64_t h = 0xcbf29ce484222325ull;
  for (uint32_t y = first_row; y < first_row + rows; ++y) {
    for (uint32_t x = 0; x < row_bytes; x += 8) {
      uint64_t w;
      std::memcpy(&w, blocks + size_t(y) * pitch + x, 8);
      h = (h ^ w) * 0x100000001b3ull;
      h ^= h >> 29;
    }
  }
  return h;
}

}  // namespace

void ReplaceButtonPicture(uint8_t *blocks, uint32_t blocks_w, uint32_t blocks_h, uint32_t pitch) {
  const bool diagram = blocks_w == 256 && blocks_h == 128;
  if (!diagram && (blocks_w != blocks_h || (blocks_w != 8 && blocks_w != 16 && blocks_w != 32)))
    return;
  static const bool xbox = REXCVAR_GET(deadpool_button_pictures) == "xbox";
  const uint64_t hash = Hash(blocks, diagram ? 10 : 0, diagram ? 2 : blocks_h, blocks_w * 16, pitch);
  for (const pictures::Picture &p : pictures::kPictures) {
    if (p.hash != hash || p.width != blocks_w * 4 || p.height != blocks_h * 4)
      continue;
    const int way = xbox ? 2 : REXCVAR_GET(input_xbox_layout) ? 1 : 0;
    if (p.list[way] == 65535)
      return;
    const pictures::List &list = pictures::kLists[p.list[way]];
    for (uint32_t i = 0; i < list.count; ++i) {
      const uint16_t *e = pictures::kPlaces[list.first + i];
      std::memcpy(blocks + size_t(e[0] / blocks_w) * pitch + size_t(e[0] % blocks_w) * 16, pictures::kBlocks[e[1]], 16);
    }
    static std::atomic<uint32_t> told{0};
    if (told.fetch_add(1) < 80)
      REXLOG_WARN("[deadpool] button picture {} ({}x{}) is ours, {}", int(&p - pictures::kPictures), p.width, p.height,
                  way == 2 ? "xbox" : way ? "switch by position" : "switch by letter");
    return;
  }
}

}  // namespace deadpool
