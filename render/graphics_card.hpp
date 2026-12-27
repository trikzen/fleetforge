#pragma once

namespace ff {

// Call before the window opens. Linux inside Windows (WSL) lets the processor do all the drawing
// unless a program asks for the graphics card, and for 3D that is many times slower. Does nothing on
// other systems.
void askForGraphicsCard();

}  // namespace ff
