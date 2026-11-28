# C++ unit tests (gtest). Opt-in: configure with -DMESHMONK_BUILD_TESTS=ON.
# Prefers a system GTest; falls back to a pinned FetchContent download only when
# none is found, so the default build never downloads anything.
find_package(GTest QUIET)
if(NOT GTest_FOUND)
  include(FetchContent)
  set(INSTALL_GTEST
      OFF
      CACHE BOOL "" FORCE)
  set(gtest_force_shared_crt
      ON
      CACHE BOOL "" FORCE)
  FetchContent_Declare(
    googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.tar.gz
    URL_HASH
      SHA256=8ad598c73ad796e0d8280b082cebd82a630d73e73cd3c70057938a6501bba5d7)
  FetchContent_MakeAvailable(googletest)
endif()

add_executable(
  meshmonk_cpp_tests
  test_rigid_transformer.cpp test_visco_elastic_transformer.cpp
  test_downsampler.cpp test_correspondence_filter.cpp test_inlier_detector.cpp)
target_link_libraries(meshmonk_cpp_tests PRIVATE meshmonk_lib GTest::gtest_main)
# Test sources include internal library headers that pull in OpenMesh.
if(WIN32)
  target_link_libraries(meshmonk_cpp_tests PRIVATE OpenMeshCore OpenMeshTools)
else()
  target_link_libraries(meshmonk_cpp_tests PRIVATE OpenMeshCoreStatic
                                                   OpenMeshToolsStatic)
endif()
target_include_directories(meshmonk_cpp_tests
                           PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
if(MSVC)
  target_compile_definitions(meshmonk_cpp_tests PRIVATE _USE_MATH_DEFINES)
endif()

include(GoogleTest)
gtest_discover_tests(meshmonk_cpp_tests)
