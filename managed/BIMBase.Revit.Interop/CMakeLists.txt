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

set(interop_sources
    IsExternalInit.cs
    LibraryImportAttribute.net48.cs
    Creation/Document.cs
    Creation/ItemFactoryBase.cs
    DB/Arc.cs
    DB/BusinessKey.cs
    DB/Curve.cs
    DB/DatumPlane.cs
    DB/Document.Braces.cs
    DB/Document.Frame.cs
    DB/Document.Parameters.cs
    DB/Document.cs
    DB/Element.cs
    DB/FamilyInstance.cs
    DB/FamilySymbol.cs
    DB/Grid.cs
    DB/Level.cs
    DB/LevelInfo.cs
    DB/Line.cs
    DB/Point3.cs
    DB/StoreyInfo.cs
    DB/Structure/BraceAction.cs
    DB/Structure/BraceOptions.cs
    DB/Structure/BracePreview.cs
    DB/Structure/StructuralCategory.cs
    DB/Structure/StructuralKind.cs
    DB/Structure/StructuralMaterial.cs
    DB/Structure/StructuralParameter.cs
    DB/Structure/StructuralType.cs
    DB/Transaction.cs
    Exceptions/InteropException.cs
    Interop/NativeMethods.Braces.cs
    Interop/NativeMethods.Creation.cs
    Interop/NativeMethods.Document.cs
    Interop/NativeMethods.Grid.cs
    Interop/NativeMethods.cs)

source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}" FILES ${interop_sources})
bimbase_add_managed_library(BIMBase.Revit.Interop
    DEPENDS BIMBase.Revit.Native
    SOURCES ${interop_sources})
