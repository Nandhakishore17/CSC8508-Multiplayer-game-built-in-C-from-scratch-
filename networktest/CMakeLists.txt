project(networktest LANGUAGES CXX)

################################################################################
# Source groups
################################################################################

################################################################################
# Target
################################################################################
add_executable(testserver)

target_sources(testserver
  PUBLIC
  FILE_SET HEADERS
  PRIVATE
  main.cpp "Netcode.cpp" "Netcode.h")

target_link_libraries(testserver
  PRIVATE
    CSC8503::CSC8503
)

add_executable(testclient)

target_sources(testclient
  PUBLIC
  FILE_SET HEADERS
  PRIVATE
 "testclient.cpp" "Netcode.cpp" "Netcode.h")

target_link_libraries(testclient
  PRIVATE
    CSC8503::CSC8503
)