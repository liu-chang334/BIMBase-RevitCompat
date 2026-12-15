/**
 * @file BimBaseSdk.h
 * @brief 为原生 DLL 内部实现集中引入平台、标准库及 BIMBase KIT 2027 依赖。
 * @note KIT 头文件依赖前置声明和未限定名称。保留引入顺序，避免将这些命名空间暴露给 C 接口调用方。
 */
#pragma once

#include <afxwin.h>
#include <afxext.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <deque>
#include <limits>
#include <optional>
#include <string_view>
#include <tuple>
#include <map>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>
using namespace std;

#include <BPExportMacros.h>
#include <PKPMExportMacros.h>
#include <P3DDC/P3DDCAPI.h>
#include <P3DGeomObject/P3DGeomObjectPublicAPI.h>
#include <JsonCpp/JsonCppAPI.h>
#include <BPBase/BPBaseAPI.h>
#include <BPDisplay/BPDisplayAPI.h>
#include <BPData/BPDataAPI.h>
#include <BPDataCore/BPDataCoreAPI.h>
#include <BPInteraction/BPInteractionAPI.h>
#include <BPSolidCore/BPSolidCoreAPI.h>
#include <TgGe/TgGe.h>
#include <PBBimCore/PBBimCoreAPI.h>
#include <PBBimCoreModel/PBBimCoreModelAPI.h>
using namespace p3d;
using namespace BIMBase;
using namespace BIMBase::Core;
using namespace BIMBase::Data;
using namespace PBBim;
using namespace PBBim::PBBimCore;

#include <BPUIFrameWork/BPAsynchronousUtil.h>
#include <PBBimMaterial/PBBimMaterialAPI.h>
#include <Struct/StructModel.h>
#include <Struct/StructModelAPI.h>
#include <Struct/StructModelDef.h>
#include <Struct/PBStructTruss.h>
#include <PBBimCore/PBUserProperty.h>
