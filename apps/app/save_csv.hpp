#pragma once

#include <string>

#include "engine/run_summary.hpp"

namespace ff {

// Export CSV: writes the run, one row per seed. On the desktop to a new file in results/, in the
// browser as a download. Returns a line for the user: where it went, or what went wrong.
std::string saveCsv(const RunSummary& run);

}  // namespace ff
