#include "render/graphics_card.hpp"

#if defined(__linux__) && !defined(__EMSCRIPTEN__)
#include <cstdlib>
#include <filesystem>
#endif

namespace ff {

void askForGraphicsCard() {
#if defined(__linux__) && !defined(__EMSCRIPTEN__)
    std::error_code ignored;  // can't look: then it isn't there
    if (std::filesystem::exists("/dev/dxg", ignored)) {  // Windows' graphics cards, only in WSL
        setenv("GALLIUM_DRIVER", "d3d12", 0);  // 0: what you set yourself stays as it is
        if (std::filesystem::exists("/usr/lib/wsl/lib/nvidia-smi", ignored)) {
            setenv("MESA_D3D12_DEFAULT_ADAPTER_NAME", "NVIDIA", 0);
        }
    }
#endif
}

}  // namespace ff
