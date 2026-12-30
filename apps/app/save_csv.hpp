#pragma once

#include <string>
#include <vector>

#include "engine/run_csv.hpp"

namespace ff {

// Export CSV: writes these runs to one file, a row for each of their seeds. On the desktop a new file
// in results/, in the browser a download. Returns a line for the user: where it went, or what went
// wrong.
std::string saveCsv(const std::vector<NamedRun>& runs);

}  // namespace ff
