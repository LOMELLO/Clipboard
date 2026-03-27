file(REMOVE_RECURSE
  "Clipboard/MyButton.qml"
  "Clipboard/main.qml"
  "Clipboard/settings.qml"
)

# Per-language clean rules from dependency scanning.
foreach(lang )
  include(CMakeFiles/ClipboardApp_tooling.dir/cmake_clean_${lang}.cmake OPTIONAL)
endforeach()
