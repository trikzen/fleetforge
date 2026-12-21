// raygui is a single header. This macro makes it include its code too, and that must happen in
// exactly one .cpp file, or the linker finds every function twice.
#define RAYGUI_IMPLEMENTATION
#include "raygui.h"
