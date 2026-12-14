add_library(BIMBase.Revit.Native SHARED
    include/bimbase_revit.h
    src/Bridge.cpp
    src/Structure.h
    src/Structure.cpp
    src/Kit.h)

set(kit_include "${BIMBASE_SDK_ROOT}/Depend/include/BIMBase")
set(kit_lib "${BIMBASE_SDK_ROOT}/Depend/Lib/X64/release/BIMBase")
target_compile_features(BIMBase.Revit.Native PRIVATE cxx_std_17)
set_target_properties(BIMBase.Revit.Native PROPERTIES MSVC_RUNTIME_LIBRARY MultiThreadedDLL)
target_compile_definitions(BIMBase.Revit.Native PRIVATE
    BR_EXPORTS _AFXDLL _AFXEXT NOMINMAX UNICODE _UNICODE _HAS_STD_BYTE=0
    _SCL_SECURE_NO_WARNINGS _CRT_SECURE_NO_WARNINGS BOOST_ALL_NO_LIB
    _DISABLE_CONSTEXPR_MUTEX_CONSTRUCTOR)
# The vendor headers include legacy CP936 source files.
target_compile_options(BIMBase.Revit.Native PRIVATE
    /EHsc /bigobj /source-charset:.936 /execution-charset:utf-8 /wd4819 /wd4828 /wd4251 /wd4275)
target_include_directories(BIMBase.Revit.Native PUBLIC include PRIVATE
    "${BIMBASE_SDK_ROOT}/PublicAPI"
    "${kit_include}" "${kit_include}/P3DCore" "${kit_include}/Share"
    "${kit_include}/Share/TgGe" "${kit_include}/Share/boost" "${BIMBASE_SDK_ROOT}/Depend/include")

foreach(lib IN ITEMS BPPlatform BPUIFrameWork BPDataCore BPDataExt P3DDC
                     P3DGeomObject P3DGeomBase PBBimCoreModel Struct_Model)
    unset(kit_import)
    find_library(kit_import NAMES "${lib}" NO_CACHE REQUIRED NO_DEFAULT_PATH
        PATHS "${BIMBASE_SDK_ROOT}/Libs/Release" "${kit_lib}" "${kit_lib}/P3DCore" "${kit_lib}/Share")
    target_link_libraries(BIMBase.Revit.Native PRIVATE "${kit_import}")
endforeach()
