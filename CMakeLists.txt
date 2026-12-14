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
# C++封装层子工程
add_subdirectory(native)
# 是否构建C#互操作层,默认开启
option(BUILD_INTEROP "Build the .NET 10 LibraryImport assembly" ON)
if(BUILD_INTEROP)
    # 查找.net sdk构建工具
    find_program(DOTNET_EXECUTABLE dotnet REQUIRED)
    # 配置C#互操作层源码目录
    set(interop_dir "${CMAKE_CURRENT_SOURCE_DIR}/managed/BIMBase.Revit.Interop")
    # 创建自定义构建目标
    add_custom_target(BIMBase.Revit.Interop ALL
        COMMAND "${CMAKE_COMMAND}" -E env "DOTNET_CLI_UI_LANGUAGE=zh-CN" "DOTNET_CLI_FORCE_UTF8_ENCODING=1"   # 解决中文乱码
            "${DOTNET_EXECUTABLE}" build "${interop_dir}/BIMBase.Revit.Interop.csproj"  # 调用.net sdk编译C#工程
            --configuration "$<CONFIG>" --artifacts-path "${CMAKE_BINARY_DIR}/dotnet"
            --output "$<TARGET_FILE_DIR:BIMBase.Revit.Native>"
        SOURCES "${interop_dir}/BIMBase.Revit.Interop.csproj"   # 添加C#工程文件
                "${interop_dir}/NativeMethods.cs" "${interop_dir}/StructuralTransaction.cs"
        VERBATIM)
    # C# 自定义构建目标设置 Visual Studio 专用属性
    set_property(TARGET BIMBase.Revit.Interop PROPERTY VS_GLOBAL_ForceImportAfterCppProps
        "${CMAKE_CURRENT_SOURCE_DIR}/cmake/DotNetUtf8.props")
    # 构建依赖关系
    add_dependencies(BIMBase.Revit.Interop BIMBase.Revit.Native)
endif()
