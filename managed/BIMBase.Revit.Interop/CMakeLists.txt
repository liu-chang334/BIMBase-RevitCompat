# 关闭互操作层时，无需查找 .NET SDK。
option(BUILD_INTEROP "Build the managed BIMBase interop assembly" ON)
if(NOT BUILD_INTEROP)
    return()
endif()

# 由调用 Interop 的外部工程选择运行时。每个构建目录只输出一套 DLL。
set(INTEROP_TARGET_FRAMEWORK "net48" CACHE STRING "Target framework for BIMBase.Revit.Interop")
set_property(CACHE INTEROP_TARGET_FRAMEWORK PROPERTY STRINGS net48 net10.0-windows)
if(NOT INTEROP_TARGET_FRAMEWORK STREQUAL "net48" AND NOT INTEROP_TARGET_FRAMEWORK STREQUAL "net10.0-windows")
    message(FATAL_ERROR "INTEROP_TARGET_FRAMEWORK must be net48 or net10.0-windows.")
endif()
message(STATUS "BIMBase.Revit.Interop: ${INTEROP_TARGET_FRAMEWORK} (x64)")

bimbase_add_managed_library(BIMBase.Revit.Interop
    DEPENDS BIMBase.Revit.Native
    SOURCES NativeMethods.cs StructuralTransaction.cs IsExternalInit.cs LibraryImportAttribute.net48.cs
            Structure/StructuralTypes.cs Structure/FrameOperations.cs Structure/BraceBatch.cs)
