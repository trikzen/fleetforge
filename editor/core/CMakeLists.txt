# The map editor without a window. Never link raylib here: then a wrong include fails the build.
add_library(editor_core STATIC
  file_picker.cpp
  map_checks.cpp
  map_document.cpp
  map_files.cpp)
target_link_libraries(editor_core PUBLIC engine PRIVATE loaders project_warnings)
