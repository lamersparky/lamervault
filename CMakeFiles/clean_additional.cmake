# Additional clean files
cmake_minimum_required(VERSION 3.16)

if("${CONFIG}" STREQUAL "" OR "${CONFIG}" STREQUAL "Release")
  file(REMOVE_RECURSE
  "CMakeFiles/lamervault-core-tests_autogen.dir/AutogenUsed.txt"
  "CMakeFiles/lamervault-core-tests_autogen.dir/ParseCache.txt"
  "CMakeFiles/lamervault-gui_autogen.dir/AutogenUsed.txt"
  "CMakeFiles/lamervault-gui_autogen.dir/ParseCache.txt"
  "lamervault-core-tests_autogen"
  "lamervault-gui_autogen"
  )
endif()
