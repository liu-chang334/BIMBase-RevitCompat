/**
 * @file bimbase_revit.h
 * @brief 供托管层调用的 BIMBase 结构建模 C 接口，面向 Windows x64。
 *
 * 在 BIMBase 主线程串行调用，同一时刻只允许一个会话。br_begin() 建立目录快照，
 * br_commit() 才写入工程。无论提交或回滚是否成功，最后都要调用 br_close()。
 * 除带 _mm 后缀的截面尺寸外，跨接口传递的长度均为英尺。
 *
 * @note 调用失败后应立即复制 br_last_error() 的诊断。普通失败返回 BR_FAILED，
 *       无法确认回滚时返回 BR_ROLLBACK_UNCONFIRMED。写入请求失败后请放弃本次事务。
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef BR_EXPORTS
#define BR_API __declspec(dllexport)
#else
#define BR_API __declspec(dllimport)
#endif
// 以 C 链接导出函数，C++ 调用方同时使用 noexcept 声明。
#ifdef __cplusplus
#define BR_NOEXCEPT noexcept
extern "C" {
#else
#define BR_NOEXCEPT
#endif

/// @brief v6 新增按参考标高放置点式柱的入口，保留 v2～v5 的入口和结构布局。
enum { BR_ABI_VERSION = 6 };

/// @brief 除 br_last_error() 外，所有导出函数均返回以下状态码。
enum {
    BR_OK = 0,  ///< 操作成功。
    BR_FAILED = 1,  ///< 调用失败，可用 br_last_error() 获取诊断。
    BR_ROLLBACK_UNCONFIRMED = 2  ///< 无法确认回滚结果，须先核对工程状态。
};

/// @brief 截面选型类别，区别于创建时指定的构件类型。
enum {
    BR_COLUMNS = 1,  ///< 柱截面。
    BR_FRAMING = 2  ///< 梁和支撑共用的框架截面。
};

/// @brief 暂存构件的类型，决定提交时创建的原生对象。
enum {
    BR_BEAM = 1,  ///< 梁。
    BR_BRACE = 2,  ///< 支撑。
    BR_COLUMN = 3  ///< 柱。
};

/// @brief 有界定位曲线的几何类型。
enum { BR_LINE = 1, BR_ARC = 2 };

/// @brief 构件材料选项，可跟随楼层或指定混凝土、钢材等级。
enum { BR_FOLLOW_STOREY = 0, BR_C30, BR_C40, BR_C50, BR_Q235, BR_Q355 };
/// @brief 独立支撑的批量操作，依次为补齐、修改、删除和仅保留外围。
enum { BR_ADD_BRACES = 0, BR_EDIT_BRACES, BR_DELETE_BRACES, BR_KEEP_PERIMETER };

// 与 Revit BuiltInParameter 对应的参数编号。
#define BR_BASE_LEVEL (-1001350LL)
#define BR_TOP_LEVEL (-1001351LL)
#define BR_BASE_OFFSET (-1001357LL)
#define BR_TOP_OFFSET (-1001358LL)
#define BR_REFERENCE_LEVEL (-1001383LL)

typedef uint64_t BR_Session;  ///< br_begin() 分配的会话句柄，br_close() 后失效。
typedef int64_t BR_Id;  ///< 当前会话内的标高、轴线、族、类型、实例或预览 ID。

#pragma pack(push, 8)

/// @brief 跨 ABI 传递的三维坐标，单位为英尺。
typedef struct BR_Point {
    double x, y, z;
} BR_Point;

/// @brief 有界轴线的绝对坐标，单位为英尺。圆弧按起点、弧上点、终点的顺序经过三点。
typedef struct BR_Curve {
    int32_t kind;  ///< BR_LINE 或 BR_ARC。
    BR_Point start, end;
    BR_Point point_on_arc;  ///< 区分不同弧段的弧上内点，直线忽略此字段。
} BR_Curve;

/// @brief BIMBase 工程内的业务键，由类 ID 与数据 ID 组成。
typedef struct BR_Key {
    int64_t class_id, data_id;
} BR_Key;

/// @brief 标高记录。结构层底记录同时携带所属楼层信息。
typedef struct BR_Level {
    BR_Id id;
    double elevation;
    double height;  ///< 层高，独立层顶和统一标高为 0。
    int32_t floor_number;
} BR_Level;

/// @brief 会话内的族类型快照，名称由原生层持有，有效期至 br_close()。
typedef struct BR_Symbol {
    BR_Id id;  ///< 创建构件时使用的类型 ID。
    BR_Id family_id;  ///< 同类别、同截面类型名的已有截面共享的族 ID。
    BR_Key section;  ///< BIMBase 标准截面业务键，临时矩形类型的两个字段均为 0。
    const wchar_t *family_name;  ///< UTF-16 族名。
    const wchar_t *name;  ///< UTF-16 类型名。
    int32_t category;  ///< BR_COLUMNS 或 BR_FRAMING。
    double width, height;  ///< 截面包围盒尺寸，单位为英尺。
} BR_FamilySymbol;

/// @brief 保留 ABI v2 的旧类型名和结构体标签，供现有 C/C++ 调用方使用。
typedef BR_FamilySymbol BR_Symbol;

/// @brief 支撑预览参数，新增或更换截面时使用毫米尺寸，新增时使用两端竖向偏移。
typedef struct BR_BraceOptions {
    int32_t action, width_mm, height_mm;
    int32_t material;  ///< 编辑时 -1 表示保留原材料。
    int32_t change_section, cross;  ///< 非零分别表示修改截面、按交叉形式补齐支撑。
    double start_offset, end_offset;  ///< 支撑低端与高端的竖向偏移，单位为英尺。
} BR_BraceOptions;

/// @brief 支撑预览结果，供核对操作范围及选择待提交方案。
typedef struct BR_BracePreview {
    BR_Id id;  ///< 仅最新有效预览可用于 br_stage_braces()。
    int32_t count, remaining;  ///< 本次影响的数量和操作后预计保留的独立支撑总数。
} BR_BracePreview;
#pragma pack(pop)

/**
 * @brief 读取当前线程最近一次桥接调用的 UTF-8 诊断。
 * @return 原生层持有的字符串指针，无诊断时指向空串。请在下一次桥接调用前复制，调用方不得释放。
 */
BR_API const char *br_last_error(void) BR_NOEXCEPT;

/**
 * @brief 为活动的可编辑工程打开独占会话，读取标高和截面类型目录。
 * @param[in] abi 调用方使用的 BR_ABI_VERSION。
 * @param[in] name_utf8 非空的 UTF-8 事务名称，用于工程撤销记录。
 * @param[out] session 新会话句柄。结束后仍需调用 br_close()。
 * @param[out] levels 初始结构边界数（含独立层顶），v4 还计入工程统一标高。
 * @param[out] family_symbol_count 工程已有截面生成的初始类型条目数。
 * @retval BR_OK 会话已打开，尚未修改工程。
 * @retval BR_FAILED 版本、参数、活动工程或会话状态不满足要求，或目录读取失败。
 */
BR_API int32_t br_begin(int32_t abi, const char *name_utf8, BR_Session *session, int32_t *levels,
                        int32_t *family_symbol_count) BR_NOEXCEPT;

/**
 * @brief 按目录下标读取事务开始时的标高快照，供调用方构造楼层的底、顶标高关系。
 * @param[in] session 已打开的会话。
 * @param[in] index 从 0 开始。结构边界按高程升序排列，v4 在其后追加统一标高，保持楼层底顶相邻。
 * @param[out] level 标高快照。创建构件使用其中的 id，统一标高须与唯一的结构边界等高。
 * @return 成功返回 BR_OK，读取失败返回 BR_FAILED。
 */
BR_API int32_t br_level(BR_Session session, int32_t index, BR_Level *level) BR_NOEXCEPT;

/**
 * @brief 按绝对高程暂存工程统一标高，提交时创建 BPLevelData。
 * @param[in] session 当前可写会话。
 * @param[in] elevation 有限高程，单位为英尺。
 * @param[out] level 新标高的会话 ID 及高程，层高和楼层号均为 0。
 * @return 成功返回 BR_OK，统一标高重复、输入或事务状态无效时返回会话错误码。
 * @note 不创建物理楼层或平面视图。br_level() 仍读取初始快照。
 */
BR_API int32_t br_create_level(BR_Session session, double elevation, BR_Level *level) BR_NOEXCEPT;

/**
 * @brief 暂存一条水平直线或圆弧轴线，并分配未占用的轴号。
 * @param[in] session 当前可写的 v5 会话。
 * @param[in] curve 有界基线，工程绝对坐标，单位为英尺。圆弧的内点用于确定弧段。
 * @param[out] grid 本会话内的轴线 ID，可用于改名和读取，不是工程业务键。
 * @return 成功返回 BR_OK，曲线、工程或事务无效时返回会话错误码。
 */
BR_API int32_t br_create_grid(BR_Session session, const BR_Curve *curve, BR_Id *grid) BR_NOEXCEPT;

/**
 * @brief 修改本次事务新建轴线的主轴号，提交时随轴线一起写入。
 * @param[in] session 当前可写会话。
 * @param[in] grid br_create_grid() 返回的会话 ID。
 * @param[in] name 调用期间有效、以空字符结尾的 UTF-16 轴号。禁止空白名称和重复轴号。
 * @return 成功返回 BR_OK，名称冲突、轴线或事务无效时返回会话错误码。
 */
BR_API int32_t br_set_grid_name(BR_Session session, BR_Id grid, const wchar_t *name) BR_NOEXCEPT;

/**
 * @brief 提交前读取草稿，提交后按业务键及 GUID 重新读取工程轴线。
 * @param[in] session 创建轴线的会话，须尚未关闭或回滚。
 * @param[in] grid br_create_grid() 返回的会话 ID。
 * @param[out] curve 以英尺表示的有向水平基线，kind 区分直线与圆弧。
 * @param[out] name 会话持有的 UTF-16 主轴号，须在下次桥接调用前复制，调用方不得释放。
 * @return 成功返回 BR_OK，读取失败返回 BR_FAILED，不改变已提交状态。
 */
BR_API int32_t br_grid(BR_Session session, BR_Id grid, BR_Curve *curve, const wchar_t **name) BR_NOEXCEPT;

/**
 * @brief 按目录下标读取族类型及其对应的 BIMBase 截面业务键。
 * @param[in] session 已打开的会话。
 * @param[in] index 从 0 开始的类型下标。
 * @param[out] family_symbol 类型快照。建模使用 id，分组使用 family_id，名称指针由会话持有。
 * @return 成功返回 BR_OK，读取失败返回 BR_FAILED。
 */
BR_API int32_t br_symbol(BR_Session session, int32_t index, BR_FamilySymbol *family_symbol) BR_NOEXCEPT;

/**
 * @brief 按类别和尺寸复用或登记临时矩形类型，供本会话内的构件引用。
 * @param[in] session 尚未提交的会话。
 * @param[in] category BR_COLUMNS 或 BR_FRAMING。
 * @param[in] width_mm 截面宽度，正整数毫米。
 * @param[in] height_mm 截面高度，正整数毫米。
 * @param[out] family_symbol 临时类型，section 为空键。提交使用该类型的构件时才获取或创建实际截面。
 * @return 类型可用时返回 BR_OK，失败时返回会话错误码。
 */
BR_API int32_t br_rectangular_symbol(BR_Session session, int32_t category, int32_t width_mm, int32_t height_mm,
                                     BR_FamilySymbol *family_symbol) BR_NOEXCEPT;

/**
 * @brief 为暂存构件指定材料，提交时写入并回读校验。
 * @param[in] session 尚未提交的会话。
 * @param[in] instance 创建构件时返回的临时实例 ID。
 * @param[in] material BR_FOLLOW_STOREY 或指定的混凝土、钢材等级枚举值。
 * @return 更新成功返回 BR_OK，失败时返回会话错误码。
 */
BR_API int32_t br_set_material(BR_Session session, BR_Id instance, int32_t material) BR_NOEXCEPT;

/**
 * @brief 统计当前工程快照中带有效重建标记的构件，供调用方确认替换范围。
 * @param[in] session 尚未提交的会话。首次检查会保存快照，后续检查复用该快照。
 * @param[out] count 标记与构件 GUID 匹配的柱、梁和独立支撑总数。
 * @return 统计成功返回 BR_OK，读取失败返回 BR_FAILED。
 */
BR_API int32_t br_frame_count(BR_Session session, int32_t *count) BR_NOEXCEPT;

/**
 * @brief 核对已确认的构件数量，并将本次操作设为框架替换。
 * @param[in] session 已调用 br_frame_count() 且未暂存构件或支撑批次的会话。
 * @param[in] expected_count 调用方确认的原框架构件数，允许为 0。
 * @return 准备成功返回 BR_OK，数量不符或会话不可写时返回错误码。
 * @note 此时不删除构件。br_commit() 会复核快照，并拒绝用空批次清除原框架。
 */
BR_API int32_t br_prepare_frame(BR_Session session, int32_t expected_count) BR_NOEXCEPT;

/**
 * @brief 在工程快照上预演独立支撑的补齐、修改、删除或仅保留外围操作。
 * @param[in] session 未准备框架替换、未暂存构件或支撑批次的会话。
 * @param[in] options 批量操作及选用的截面、材料和布置参数。
 * @param[out] preview 本次预览 ID、受影响数量及预计剩余数量。
 * @return 预览成功返回 BR_OK，参数或快照无效时返回 BR_FAILED。
 * @note 预览不修改工程。开始重新计算时会清除旧预览，即使新参数校验失败也需重新预览。
 */
BR_API int32_t br_preview_braces(BR_Session session, const BR_BraceOptions *options, BR_BracePreview *preview) BR_NOEXCEPT;

/**
 * @brief 将已确认的支撑预览暂存为本次事务的唯一写入任务。
 * @param[in] session 生成该预览的会话。
 * @param[in] preview_id 最新非空预览的 ID，编辑时须选择截面或材料变更。
 * @return 暂存成功返回 BR_OK，预览过期、操作为空或会话不可写时返回错误码。
 * @see br_preview_braces(), br_commit()
 */
BR_API int32_t br_stage_braces(BR_Session session, BR_Id preview_id) BR_NOEXCEPT;

/**
 * @brief 暂存一根柱的平面位置和初始标高，提交时由标高及偏移计算两端高程。
 * @param[in] session 尚未提交的会话。
 * @param[in] point 平面放置点，z 应为 0。
 * @param[in] family_symbol_id BR_COLUMNS 类别的类型 ID。
 * @param[in] level 初始标高 ID。提交前用 br_set_level() 补齐底、顶标高约束。
 * @param[out] instance 供后续设置参数和查询业务键的临时实例 ID。
 * @return 暂存成功返回 BR_OK，失败时返回会话错误码。
 */
BR_API int32_t br_new_column(BR_Session session, BR_Point point, BR_Id family_symbol_id, BR_Id level, BR_Id *instance) BR_NOEXCEPT;

/**
 * @brief 按点和参考标高暂存竖直结构柱，默认从结构层底延伸到本层层顶。要求 ABI v6。
 * @param[in] session 尚未提交的会话。
 * @param[in] location 工程平面坐标，单位为英尺。z 传 0 或参考标高的绝对高程，偏移另设。
 * @param[in] family_symbol_id 本会话中 BR_COLUMNS 类别的类型 ID。
 * @param[in] level 结构边界或唯一匹配该边界的统一标高 ID。独立层顶须在提交前另设底标高。
 * @param[in] structural_type 仅支持 BR_COLUMN。
 * @param[out] instance 暂存柱的实例 ID，可设置标高、偏移和材料，提交后可查询业务键。
 * @return 成功返回 BR_OK，位置、选型、标高或会话无效时返回错误码。
 */
BR_API int32_t br_new_family_instance_at_point(BR_Session session, BR_Point location, BR_Id family_symbol_id, BR_Id level,
                                               int32_t structural_type, BR_Id *instance) BR_NOEXCEPT;

/**
 * @brief 在参考标高上暂存一个曲线定位的结构族实例，创建后即可提交。
 * @param[in] session 尚未提交的会话。
 * @param[in] curve 调用期间有效的直线段或水平圆弧，端点高程不叠加标高。
 * @param[in] family_symbol_id 当前会话中 BR_FRAMING 类别的类型 ID。
 * @param[in] level 当前会话的标高 ID。梁优先归入下层，支撑按轴线与标高的关系选取相邻楼层。
 * @param[in] structural_type BR_BEAM 或 BR_BRACE。支撑只接受直线段。
 * @param[out] instance 暂存实例 ID，可设置材料并在提交后查询业务键。
 * @return 成功返回 BR_OK，输入无效、组合不支持或会话不可写时返回错误码。
 */
BR_API int32_t br_new_family_instance(BR_Session session, const BR_Curve *curve, BR_Id family_symbol_id, BR_Id level,
                                      int32_t structural_type, BR_Id *instance) BR_NOEXCEPT;

/**
 * @brief 按绝对坐标暂存直梁或直支撑，标高用于确定所属结构楼层。
 * @param[in] session 尚未提交的会话。
 * @param[in] start 轴线起点，含实际高程。
 * @param[in] end 轴线终点，须与起点形成有效线段。
 * @param[in] family_symbol_id BR_FRAMING 类别的类型 ID，梁与支撑共用此类截面。
 * @param[in] level 梁传层顶标高 ID。支撑传层底标高 ID，并另设 BR_REFERENCE_LEVEL。
 * @param[in] kind BR_BEAM 或 BR_BRACE。
 * @param[out] instance 暂存构件的临时实例 ID。
 * @return 暂存成功返回 BR_OK，失败时返回会话错误码。
 */
BR_API int32_t br_new_framing(BR_Session session, BR_Point start, BR_Point end, BR_Id family_symbol_id, BR_Id level, int32_t kind,
                              BR_Id *instance) BR_NOEXCEPT;

/**
 * @brief 修改暂存柱的底、顶约束或支撑的参考标高。
 * @param[in] session 尚未提交的会话。
 * @param[in] instance 柱或支撑的临时实例 ID。
 * @param[in] parameter 柱使用 BR_BASE_LEVEL 或 BR_TOP_LEVEL，支撑使用 BR_REFERENCE_LEVEL。
 * @param[in] level 当前会话中的目标标高 ID。支撑参考标高变更保留两端绝对坐标。
 * @return 更新成功返回 BR_OK，构件与参数不匹配或会话无效时返回错误码。
 */
BR_API int32_t br_set_level(BR_Session session, BR_Id instance, int64_t parameter, BR_Id level) BR_NOEXCEPT;

/**
 * @brief 设置暂存柱相对底标高或顶标高的竖向偏移。
 * @param[in] session 尚未提交的会话。
 * @param[in] instance 柱的临时实例 ID。
 * @param[in] parameter BR_BASE_OFFSET 或 BR_TOP_OFFSET。
 * @param[in] feet 相对对应标高的偏移量，单位为英尺。
 * @return 更新成功返回 BR_OK，失败时返回会话错误码。
 */
BR_API int32_t br_set_offset(BR_Session session, BR_Id instance, int64_t parameter, double feet) BR_NOEXCEPT;

/**
 * @brief 校验并提交暂存的标高、轴线、构件、框架替换或支撑批次，非空写入合并为一个撤销组。
 * @param[in] session 要提交的会话。调用方完成业务键查询后仍须调用 br_close()。
 * @retval BR_OK 提交成功，普通空事务也可成功。
 * @retval BR_FAILED 会话无效、校验失败、此前写入请求已失败或本次写入失败。
 * @retval BR_ROLLBACK_UNCONFIRMED 无法确认已恢复写入前的工程状态，请核对模型后再重试。
 */
BR_API int32_t br_commit(BR_Session session) BR_NOEXCEPT;

/**
 * @brief 按临时 ID 找到本次新建的构件，复核 GUID 后返回工程业务键。
 * @param[in] session 已成功提交且尚未关闭的会话。
 * @param[in] instance 创建构件时返回的临时实例 ID。
 * @param[out] key 已写入构件的业务键，区别于 BR_FamilySymbol 的截面业务键。
 * @return 查询成功返回 BR_OK，实例无效、被撤销或被替换等情况返回 BR_FAILED。
 */
BR_API int32_t br_instance_key(BR_Session session, BR_Id instance, BR_Key *key) BR_NOEXCEPT;

/**
 * @brief 放弃未提交的改动并结束可写状态，已提交的工程修改不能通过此函数撤销。
 * @param[in] session 待回滚的会话。调用后仍须调用 br_close()。
 * @retval BR_OK 已放弃暂存操作。
 * @retval BR_FAILED 会话无效、已结束或调用上下文无效。
 * @retval BR_ROLLBACK_UNCONFIRMED 先前提交失败且无法确认工程恢复结果。
 */
BR_API int32_t br_rollback(BR_Session session) BR_NOEXCEPT;

/**
 * @brief 释放会话及其目录和暂存数据，使会话 ID 和借用的名称指针失效。
 * @param[in] session br_begin() 返回的有效句柄。提交、回滚、出错或切换工程后均需关闭。
 * @return 关闭成功返回 BR_OK，句柄或调用上下文无效时返回 BR_FAILED。
 */
BR_API int32_t br_close(BR_Session session) BR_NOEXCEPT;

#ifdef __cplusplus
}
#endif
