# SDK 项目自动编译子目录中的 .cs，这里仅同步 Visual Studio 源文件视图。
file(GLOB_RECURSE case_sources CONFIGURE_DEPENDS RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}" "*.cs")
list(FILTER case_sources EXCLUDE REGEX "^(bin|obj|artifacts)/")
bimbase_add_managed_library(ApiTests
    DEPENDS BIMBase.Revit.Interop
    BUILD_ARGS "-p:BIMBaseInteropAssembly=$<TARGET_FILE_DIR:BIMBase.Revit.Native>/BIMBase.Revit.Interop.dll"
    SOURCES ${case_sources})
