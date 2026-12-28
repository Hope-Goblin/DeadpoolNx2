#pragma once
// The picture behind everything, made by arithmetic when the launcher starts: nothing of the game's is in it.
#include "canvas.h"

namespace scenery
{
    inline constexpr int kDrift = 40;       // columns a panel's pictures have beside the ones shown

    void Backdrop(ui::Picture& out, int width, int height);
    // The menu's card, a city at night: what is far (opaque) and what is near (its colours times its opacity), each
    // kDrift wider than the panel.
    void Rooftops(ui::Picture& far, ui::Picture& near, int width, int height);
}
