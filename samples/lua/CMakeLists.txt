if(NOT DARMOK_BUILD_LUA)
  return()
endif()

darmok_sample_setup(
  TARGET darmok-samples-lua
)

# the lua scripts are not imported assets, the app looks for assets/main.lua in the working directory
add_custom_command(TARGET darmok-samples-lua POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory
    ${CMAKE_CURRENT_SOURCE_DIR}/assets
    $<TARGET_FILE_DIR:darmok-samples-lua>/assets
  COMMENT "copying lua sample scripts"
)
