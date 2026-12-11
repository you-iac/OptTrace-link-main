cmake_minimum_required(VERSION 3.7)
project(otl_sdk LANGUAGES C CXX)
if(WIN32)
  enable_language(RC)
endif()

option(OTL_BUILD_TESTS "Build C++ test executables" ON)
option(OTL_BUILD_EXAMPLES "Build C/C++ examples" ON)
math(EXPR OTL_POINTER_BITS "${CMAKE_SIZEOF_VOID_P} * 8")
message(STATUS "OTL SDK target: ${CMAKE_SYSTEM_PROCESSOR}, ${OTL_POINTER_BITS}-bit")

set(OTL_SDK_CXX_STANDARD "" CACHE STRING "C++ standard; empty = 14 for GCC < 7, otherwise 17")
if(NOT OTL_SDK_CXX_STANDARD)
  if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 7)
    set(OTL_SDK_CXX_STANDARD 14)
  else()
    set(OTL_SDK_CXX_STANDARD 17)
  endif()
endif()
set(CMAKE_CXX_STANDARD ${OTL_SDK_CXX_STANDARD})
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(otl_sdk SHARED
  src/crc.cpp
  src/protocol.cpp
  src/link.cpp
  src/discovery.cpp
  src/rtsp.cpp
  src/endpoint.cpp
  src/client.cpp
  src/client_objects.cpp
  src/client_device.cpp
  src/client_business.cpp
  src/bp.cpp
  src/huafei.cpp
  src/huafei_mock.cpp
  src/mock_device.cpp
  src/c_api.cpp
  resources/otl_sdk.rc
)

target_include_directories(otl_sdk
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_definitions(otl_sdk PRIVATE OTL_SDK_BUILD)

if(MSVC)
  target_compile_options(otl_sdk PRIVATE /W4 /permissive-)
else()
  target_compile_options(otl_sdk PRIVATE -Wall -Wextra -Wpedantic)
endif()

find_package(Threads REQUIRED)
target_link_libraries(otl_sdk PRIVATE Threads::Threads)

if(WIN32)
  target_link_libraries(otl_sdk PRIVATE ws2_32)
endif()

# Keep the DLL self-contained for ctypes: avoid MinGW runtime DLL dependencies.
if(MINGW)
  target_link_options(otl_sdk PRIVATE -static -static-libgcc -static-libstdc++)
endif()

if(OTL_BUILD_TESTS)
  add_executable(otl_endpoint_test
    tests/endpoint_concurrency.cpp
    src/crc.cpp
    src/protocol.cpp
    src/link.cpp
    src/endpoint.cpp
  )
  target_include_directories(otl_endpoint_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
  target_compile_definitions(otl_endpoint_test PRIVATE OTL_SDK_STATIC)
  target_link_libraries(otl_endpoint_test PRIVATE Threads::Threads)
  if(WIN32)
    target_link_libraries(otl_endpoint_test PRIVATE ws2_32)
  endif()
  set_target_properties(otl_endpoint_test PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
  )
endif()

if(OTL_BUILD_EXAMPLES)
  add_library(otl_sdk_static STATIC
    src/crc.cpp
    src/protocol.cpp
    src/link.cpp
    src/discovery.cpp
    src/rtsp.cpp
    src/endpoint.cpp
    src/client.cpp
    src/client_objects.cpp
    src/client_device.cpp
    src/client_business.cpp
    src/bp.cpp
    src/huafei.cpp
    src/huafei_mock.cpp
    src/mock_device.cpp
  )
  target_include_directories(otl_sdk_static PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_definitions(otl_sdk_static PUBLIC OTL_SDK_STATIC)
  target_link_libraries(otl_sdk_static PRIVATE Threads::Threads)
  if(WIN32)
    target_link_libraries(otl_sdk_static PRIVATE ws2_32)
  endif()

  add_executable(otl_example_c examples/c/otl_demo.c)
  target_link_libraries(otl_example_c PRIVATE otl_sdk)

  add_executable(otl_example_cpp examples/cpp/otl_demo.cpp)
  target_link_libraries(otl_example_cpp PRIVATE otl_sdk_static Threads::Threads)
  if(WIN32)
    target_link_libraries(otl_example_cpp PRIVATE ws2_32)
  endif()
  if(MINGW)
    target_link_options(otl_example_cpp PRIVATE -static -static-libgcc -static-libstdc++)
  endif()

  add_executable(otl_objects_test tests/objects_test.cpp)
  target_link_libraries(otl_objects_test PRIVATE otl_sdk_static Threads::Threads)
  if(WIN32)
    target_link_libraries(otl_objects_test PRIVATE ws2_32)
  endif()
  if(MINGW)
    target_link_options(otl_objects_test PRIVATE -static -static-libgcc -static-libstdc++)
  endif()
  set_target_properties(otl_objects_test PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
  )

  add_executable(otl_huafei_frame_test tests/huafei_frame_test.cpp)
  target_link_libraries(otl_huafei_frame_test PRIVATE otl_sdk_static Threads::Threads)
  if(WIN32)
    target_link_libraries(otl_huafei_frame_test PRIVATE ws2_32)
  endif()
  if(MINGW)
    target_link_options(otl_huafei_frame_test PRIVATE -static -static-libgcc -static-libstdc++)
  endif()
  set_target_properties(otl_huafei_frame_test PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
  )

  add_executable(otl_example_huafei_c examples/c/huafei_demo.c)
  target_link_libraries(otl_example_huafei_c PRIVATE otl_sdk)

  add_executable(otl_example_huafei examples/cpp/huafei_demo.cpp)
  target_link_libraries(otl_example_huafei PRIVATE otl_sdk_static Threads::Threads)
  if(WIN32)
    target_link_libraries(otl_example_huafei PRIVATE ws2_32)
  endif()
  if(MINGW)
    target_link_options(otl_example_huafei PRIVATE -static -static-libgcc -static-libstdc++)
  endif()

  add_executable(otl_example_cpp_shared examples/cpp/otl_shared_demo.cpp)
  target_link_libraries(otl_example_cpp_shared PRIVATE otl_sdk Threads::Threads)
  if(WIN32)
    target_link_libraries(otl_example_cpp_shared PRIVATE ws2_32)
  endif()

  # 无人机载荷示例（给用户的最小可用工程）
  add_executable(drone_demo examples/drone/drone_demo.c)
  target_link_libraries(drone_demo PRIVATE otl_sdk)
  add_executable(drone_demo_cpp examples/drone/drone_demo.cpp)
  target_link_libraries(drone_demo_cpp PRIVATE otl_sdk Threads::Threads)
  if(WIN32)
    target_link_libraries(drone_demo_cpp PRIVATE ws2_32)
  endif()
  set_target_properties(drone_demo drone_demo_cpp PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
  )

  set_target_properties(otl_example_c otl_example_cpp otl_example_cpp_shared otl_example_huafei_c otl_example_huafei PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
  )
endif()

set_target_properties(otl_sdk PROPERTIES
  PREFIX ""
  OUTPUT_NAME "otl_sdk"
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
  LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
  ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib"
)

set(OTL_SDK_PYTHON_DIR "${CMAKE_CURRENT_SOURCE_DIR}/python" CACHE PATH
    "Path to the Python package directory")

include(GNUInstallDirs)
install(TARGETS otl_sdk
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
  LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
)
if(TARGET otl_sdk_static)
  install(TARGETS otl_sdk_static ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
endif()
install(FILES LICENSE.txt DESTINATION .)
install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(FILES
  docs/用户指南.md
  docs/API速查.md
  docs/指令表.md
  docs/枚举与状态.md
  docs/上位机能力适配.md
  docs/扩展对象API.md
  docs/分发与链接.md
  docs/授权模型.md
  docs/原始帧抓包.md
  DESTINATION ${CMAKE_INSTALL_DATADIR}/otl-sdk/docs
)
