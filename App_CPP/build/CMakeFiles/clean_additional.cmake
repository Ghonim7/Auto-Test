# Additional clean files
cmake_minimum_required(VERSION 3.16)

if("${CONFIG}" STREQUAL "" OR "${CONFIG}" STREQUAL "Release")
  file(REMOVE_RECURSE
  "CMakeFiles\\InjectorPro_autogen.dir\\AutogenUsed.txt"
  "CMakeFiles\\InjectorPro_autogen.dir\\ParseCache.txt"
  "InjectorPro_autogen"
  )
endif()
