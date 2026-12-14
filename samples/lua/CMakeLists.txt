if(NOT DARMOK_BUILD_LUA)
  return()
endif()

darmok_sample_setup(
  TARGET darmok-samples-lua
)
target_link_libraries(darmok-samples-lua PUBLIC darmok-lua-lib)

# the lua scripts are not imported assets, the app looks for assets/main.lua in the working directory
# a separate target so that script changes are copied without relinking the executable
add_custom_target(darmok-samples-lua-scripts ALL
  COMMAND ${CMAKE_COMMAND} -E copy_directory
    ${CMAKE_CURRENT_SOURCE_DIR}/assets
    $<TARGET_FILE_DIR:darmok-samples-lua>/assets
  COMMENT "copying lua sample scripts"
)
set_target_properties(darmok-samples-lua-scripts PROPERTIES FOLDER "darmok/samples")
add_dependencies(darmok-samples-lua darmok-samples-lua-scripts)
