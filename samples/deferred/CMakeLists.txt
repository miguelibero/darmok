if(NOT ${DARMOK_BUILD_ASSIMP})
  return()
endif()

# sponza not included to reduce repo size, skip the sample if it was not added
if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/assets/sponza/Sponza.gltf")
  message(STATUS "skipping darmok-samples-deferred: assets/sponza/Sponza.gltf not found")
  return()
endif()

darmok_sample_setup(
  TARGET darmok-samples-deferred
  ASSETS
    darmok-import.json
)

# sponza not included to reduce repo size
# download sponza gltf from
# https://github.com/KhronosGroup/glTF-Sample-Models/tree/main/2.0/Sponza/glTF
# copy 2.0/Sponza/glTF to samples/deferred/assets/sponza folder