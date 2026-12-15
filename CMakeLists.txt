# 最小cmake版本
cmake_minimum_required(VERSION 3.24)
# 项目名称
project(BIMBaseRevitCompat LANGUAGES CXX)

# 检查平台,编译器,cpu架构
if(NOT WIN32 OR NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8
   OR NOT MSVC_CXX_ARCHITECTURE_ID STREQUAL "x64")
    message(FATAL_ERROR "BIMBase KIT 2027 requires MSVC x64. Select a Visual Studio generator with -A x64.")
endif()

# 限定构建类型为Release模式
if(CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_CONFIGURATION_TYPES "Release" CACHE STRING "Supported KIT configurations" FORCE)
elseif(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build configuration" FORCE)
elseif(NOT CMAKE_BUILD_TYPE STREQUAL "Release")
    message(FATAL_ERROR "Use -DCMAKE_BUILD_TYPE=Release with this KIT.")
endif()

# 配置BIMBase原生头路径
set(BIMBASE_SDK_ROOT "$ENV{BIMBASE_SDK_ROOT}" CACHE PATH "BIMBase KIT directory containing PublicAPI, Depend and Libs")
if(NOT EXISTS "${BIMBASE_SDK_ROOT}/PublicAPI/Struct/StructModelAPI.h")
    message(FATAL_ERROR "Set BIMBASE_SDK_ROOT to the BIMBase KIT root.")
endif()
# 配置dll输出目录
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<CONFIG>")
# C++ 封装层和 C# 互操作层子工程
include(cmake/BIMBaseManaged.cmake)
add_subdirectory(native)
add_subdirectory(managed/BIMBase.Revit.Interop)

# 完整示例和 API 测试宿主可独立构建。
set(BIMBASE_INSTALL_DIR "$ENV{BIMBASE_INSTALL_DIR}" CACHE PATH "BIMBase KIT installation containing PLATFORM")
option(BUILD_EXAMPLES "Build the example plugin libraries" ON)
if(BUILD_EXAMPLES AND TARGET BIMBase.Revit.Interop)
    set_property(GLOBAL PROPERTY USE_FOLDERS ON)
    add_subdirectory(examples)
endif()

option(BUILD_API_TESTS "Build the BIMBase API test host and reloadable cases (net48)" ON)
if(BUILD_API_TESTS AND TARGET BIMBase.Revit.Interop AND INTEROP_TARGET_FRAMEWORK STREQUAL "net48")
    add_subdirectory(tests/ApiTestHost)
    add_subdirectory(tests/ApiTests)
    set_target_properties(ApiTestHost ApiTests PROPERTIES FOLDER "tests")
endif()

# 由生成阶段创建的 ALL_BUILD 在构建结束时汇总 DLL 的生成、跳过和失败数量。
if(CMAKE_GENERATOR MATCHES "^Visual Studio")
    list(APPEND CMAKE_VS_GLOBALS
        "ForceImportAfterCppTargets=${CMAKE_CURRENT_SOURCE_DIR}/cmake/BuildSummary.targets")
endif()
