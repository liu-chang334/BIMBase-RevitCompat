# 结构专业内部实现
set(structure_sources
    src/structure/Model.h
    src/structure/Catalog.cpp
    src/structure/MemberWriter.cpp
    src/structure/Inventory.cpp
    src/structure/BraceLayout.h
    src/structure/BraceLayout.cpp
    src/structure/BraceBatch.cpp)

# 封装层构建目标
add_library(BIMBase.Revit.Native SHARED
    include/bimbase_revit.h
    src/Bridge.cpp
    src/Kit.h
    src/Structure.h
    src/Structure.cpp
    ${structure_sources})
source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}/src" PREFIX "Source Files" FILES ${structure_sources})

# 原生头目录
set(kit_include "${BIMBASE_SDK_ROOT}/Depend/include/BIMBase")
# 原生库目录
set(kit_lib "${BIMBASE_SDK_ROOT}/Depend/Lib/X64/release/BIMBase")
# 编译特征
target_compile_features(BIMBase.Revit.Native PRIVATE cxx_std_17)
# 指定MSVC运行时库
set_target_properties(BIMBase.Revit.Native PROPERTIES MSVC_RUNTIME_LIBRARY MultiThreadedDLL)
# 定义预处理宏
target_compile_definitions(BIMBase.Revit.Native PRIVATE
    BR_EXPORTS _AFXDLL _AFXEXT NOMINMAX UNICODE _UNICODE _HAS_STD_BYTE=0
    _SCL_SECURE_NO_WARNINGS _CRT_SECURE_NO_WARNINGS BOOST_ALL_NO_LIB
    _DISABLE_CONSTEXPR_MUTEX_CONSTRUCTOR)
# 设置编译器选项
# KIT 中部分无 BOM 的头文件使用 CP936。项目内含中文的 C/C++ 文件请保存为 UTF-8 with BOM。
target_compile_options(BIMBase.Revit.Native PRIVATE
    /EHsc /bigobj /source-charset:.936 /execution-charset:utf-8 /wd4819 /wd4828 /wd4251 /wd4275
    # BIMBase KIT 的 PBStructMbrRS.h 将 STRUCTMODEL_EXPORT 写在 class 之前，触发 C4091。
    /wd4091)
# 头文件搜索目录
target_include_directories(BIMBase.Revit.Native PUBLIC include PRIVATE
    "${BIMBASE_SDK_ROOT}/PublicAPI"
    "${kit_include}" "${kit_include}/P3DCore" "${kit_include}/Share"
    "${kit_include}/Share/TgGe" "${kit_include}/Share/boost" "${BIMBASE_SDK_ROOT}/Depend/include")
# 链接原生库
foreach(lib IN ITEMS BPPlatform BPUIFrameWork BPDataCore BPDataExt P3DDC
                     P3DGeomObject P3DGeomBase PBBimCoreModel Struct_Model)
    unset(kit_import)
    find_library(kit_import NAMES "${lib}" NO_CACHE REQUIRED NO_DEFAULT_PATH
        PATHS "${BIMBASE_SDK_ROOT}/Libs/Release" "${kit_lib}" "${kit_lib}/P3DCore" "${kit_lib}/Share")
    target_link_libraries(BIMBase.Revit.Native PRIVATE "${kit_import}")
endforeach()
