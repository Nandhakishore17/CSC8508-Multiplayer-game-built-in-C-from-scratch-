project(editor LANGUAGES CXX)

add_executable(editor)

target_sources(editor
  PRIVATE
    FILE_SET HEADERS
  PRIVATE
    main.cpp
    editor.cpp
)

target_link_libraries(editor PRIVATE CSC8503::CSC8503 CSC8503::OGL)
