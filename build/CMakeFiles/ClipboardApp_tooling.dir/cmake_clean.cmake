file(REMOVE_RECURSE
  "Clipboard/ui/components/MyButton.qml"
  "Clipboard/ui/main.qml"
  "Clipboard/ui/settings.qml"
)

# Per-language clean rules from dependency scanning.
foreach(lang )
  include(CMakeFiles/ClipboardApp_tooling.dir/cmake_clean_${lang}.cmake OPTIONAL)
endforeach()
