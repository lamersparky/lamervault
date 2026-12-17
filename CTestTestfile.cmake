# CMake generated Testfile for 
# Source directory: /home/delta/Downloads/lamervault-drc/LamerVault-CrossPlatform-1.0.0
# Build directory: /home/delta/Downloads/lamervault-drc/LamerVault-CrossPlatform-1.0.0/build/linux-release-gui
# 
# This file includes the relevant testing commands required for 
# testing this directory and lists subdirectories to be tested as well.
add_test([=[lamervault-core-tests]=] "/home/delta/Downloads/lamervault-drc/LamerVault-CrossPlatform-1.0.0/build/linux-release-gui/lamervault-core-tests" "/home/delta/Downloads/lamervault-drc/LamerVault-CrossPlatform-1.0.0/tests/fixtures/legacy 1.1.0 fixture.dat" "/home/delta/Downloads/lamervault-drc/LamerVault-CrossPlatform-1.0.0/build/linux-release-gui/test-data")
set_tests_properties([=[lamervault-core-tests]=] PROPERTIES  _BACKTRACE_TRIPLES "/home/delta/Downloads/lamervault-drc/LamerVault-CrossPlatform-1.0.0/CMakeLists.txt;96;add_test;/home/delta/Downloads/lamervault-drc/LamerVault-CrossPlatform-1.0.0/CMakeLists.txt;0;")
add_test([=[lamervault-cli-compatibility]=] "bash" "/home/delta/Downloads/lamervault-drc/LamerVault-CrossPlatform-1.0.0/tests/compatibility_test.sh" "/home/delta/Downloads/lamervault-drc/LamerVault-CrossPlatform-1.0.0/build/linux-release-gui/lamervault" "/home/delta/Downloads/lamervault-drc/LamerVault-CrossPlatform-1.0.0/legacy/lamervault-1.1.0" "/home/delta/Downloads/lamervault-drc/LamerVault-CrossPlatform-1.0.0/tests/fixtures/legacy 1.1.0 fixture.dat" "/home/delta/Downloads/lamervault-drc/LamerVault-CrossPlatform-1.0.0/build/linux-release-gui/test-data")
set_tests_properties([=[lamervault-cli-compatibility]=] PROPERTIES  _BACKTRACE_TRIPLES "/home/delta/Downloads/lamervault-drc/LamerVault-CrossPlatform-1.0.0/CMakeLists.txt;101;add_test;/home/delta/Downloads/lamervault-drc/LamerVault-CrossPlatform-1.0.0/CMakeLists.txt;0;")
