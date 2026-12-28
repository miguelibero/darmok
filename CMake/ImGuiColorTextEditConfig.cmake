include(FetchContent)
FetchContent_Declare(ImGuiColorTextEdit
  GIT_REPOSITORY https://github.com/goossens/ImGuiColorTextEdit.git
  GIT_TAG master
)

FetchContent_GetProperties(ImGuiColorTextEdit)
if(NOT imguicolortextedit_POPULATED)
  FetchContent_MakeAvailable(ImGuiColorTextEdit)
endif()
set(IMGUI_COLOR_TEXT_EDIT_DIR ${imguicolortextedit_SOURCE_DIR})

find_package(imgui CONFIG REQUIRED)

add_library(ImGuiColorTextEdit STATIC
  ${IMGUI_COLOR_TEXT_EDIT_DIR}/TextEditor.cpp
  ${IMGUI_COLOR_TEXT_EDIT_DIR}/TextDiff.cpp
)
add_library(ImGuiColorTextEdit::ImGuiColorTextEdit ALIAS ImGuiColorTextEdit)

target_include_directories(ImGuiColorTextEdit
  PUBLIC $<BUILD_INTERFACE:${IMGUI_COLOR_TEXT_EDIT_DIR}>
)
target_link_libraries(ImGuiColorTextEdit PUBLIC imgui::imgui)
target_compile_features(ImGuiColorTextEdit PUBLIC cxx_std_17)
set_target_properties(ImGuiColorTextEdit PROPERTIES
  FOLDER "darmok/external"
  MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL"
  POSITION_INDEPENDENT_CODE ON
)

if(MSVC)
  target_compile_options(ImGuiColorTextEdit PRIVATE /W0)
else()
  target_compile_options(ImGuiColorTextEdit PRIVATE -w)
endif()
