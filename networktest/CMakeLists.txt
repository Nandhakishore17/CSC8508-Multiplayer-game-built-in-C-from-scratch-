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

target_precompile_headers(testserver PRIVATE
    <memory>
    <unordered_set>
    <vector>
    <map>
    <set>

    <string>
    <fstream>
    <iostream>
    <iosfwd>

    <Matrix.h>
    <Vector.h>
    <Quaternion.h>

    <Plane.h>
    <Frustum.h>

    <Camera.h>
    <GameTimer.h>
    <TextureLoader.h>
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

target_precompile_headers(testclient PRIVATE
    <memory>
    <unordered_set>
    <vector>
    <map>
    <set>

    <string>
    <fstream>
    <iostream>
    <iosfwd>

    <Matrix.h>
    <Vector.h>
    <Quaternion.h>

    <Plane.h>
    <Frustum.h>

    <Camera.h>
    <GameTimer.h>
    <TextureLoader.h>
)

if (PS5)
  target_link_libraries(testserver
    PRIVATE
      PS5::Core
  )

  target_link_libraries(testclient
    PRIVATE
      PS5::Core
  )
endif()