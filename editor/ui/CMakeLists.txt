# The Map editor page: the mouse, the keys and the drawing on top of editor_core. The app uses it
# through map_editor.hpp only. Nothing but the app may link it.
add_library(editor_ui STATIC
  map_canvas.cpp
  map_editor.cpp
  open_dialog.cpp
  pick_file.cpp)
target_link_libraries(editor_ui PUBLIC editor_core widgets PRIVATE project_warnings)
