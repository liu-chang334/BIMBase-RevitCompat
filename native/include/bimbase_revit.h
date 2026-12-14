// bimbase_revit.h: C ABI 公共接口
#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef BR_EXPORTS
#define BR_API __declspec(dllexport)
#else
#define BR_API __declspec(dllimport)
#endif
// 兼容C和C++,关闭C++名字修饰
#ifdef __cplusplus
#define BR_NOEXCEPT noexcept
extern "C" {
#else
#define BR_NOEXCEPT
#endif

/// @brief ABI接口版本号
enum { BR_ABI_VERSION = 2 };

/// @brief 函数返回状态码
enum {
    BR_OK = 0,  // 成功
    BR_FAILED = 1,  // 失败
    BR_ROLLBACK_UNCONFIRMED = 2  // 回滚未确认
};

/// @brief 结构构件类别
enum {
    BR_COLUMNS = 1,  // 结构柱
    BR_FRAMING = 2  // 结构梁
};

/// @brief 结构构件类型
enum {
    BR_BEAM = 1,  // 梁
    BR_BRACE = 2,  // 支撑,斜撑
    BR_COLUMN = 3  // 柱
};

enum { BR_FOLLOW_STOREY = 0, BR_C30, BR_C40, BR_C50, BR_Q235, BR_Q355 };
enum { BR_ADD_BRACES = 0, BR_EDIT_BRACES, BR_DELETE_BRACES, BR_KEEP_PERIMETER };

// Revit内置BuiltInParameter参数编号
#define BR_BASE_LEVEL (-1001350LL)
#define BR_TOP_LEVEL (-1001351LL)
#define BR_BASE_OFFSET (-1001357LL)
#define BR_TOP_OFFSET (-1001358LL)
#define BR_REFERENCE_LEVEL (-1001383LL)

typedef uint64_t BR_Session;  // 会话句柄
typedef int64_t BR_Id;  // 当前会话中的实例ID

#pragma pack(push, 8)

/// @brief 三维坐标点
typedef struct BR_Point {
    double x, y, z;
} BR_Point;

/// @brief BIMBase工程中业务对象的标识
typedef struct BR_Key {
    int64_t class_id, data_id;
} BR_Key;

/// @brief 标高结构体
typedef struct BR_Level {
    BR_Id id;
    double elevation;
    double height;  // 实际层高。仅作为层顶的标高为 0。
    int32_t floor_number;
} BR_Level;

/// @brief 族类型结构体
typedef struct BR_Symbol {
    BR_Id id;  // 族类型id
    BR_Id family_id;  // 所属族id
    BR_Key section;  // BIMBase标准截面的业务键
    const wchar_t *family_name;  // 族名称
    const wchar_t *name;  // 族类型名称
    int32_t category;  // 结构类别
    double width, height;  // 截面包围盒尺寸，英尺
} BR_Symbol;

typedef struct BR_BraceOptions {
    int32_t action, width_mm, height_mm;
    int32_t material;  // 修改时 -1 表示保留原材料
    int32_t change_section, cross;
    double start_offset, end_offset;
} BR_BraceOptions;

typedef struct BR_BracePreview {
    BR_Id id;  // 只可提交当前会话的最后一次预览
    int32_t count, remaining;
} BR_BracePreview;
#pragma pack(pop)

// Windows x64，除带 _mm 后缀的整数截面尺寸外，长度均为英尺。必须在 BIMBase 主线程调用。
// 每次只允许一个会话。BR_Id 仅在本次会话内有效，BR_Key 用于记录提交后的业务对象。
// 除 br_last_error 外，返回 BR_OK 表示成功。BR_FAILED 表示调用失败。
// BR_ROLLBACK_UNCONFIRMED 表示无法确认回滚结果，需检查模型后再重试。
// 失败时立即复制当前线程的 UTF-8 诊断，下一次调用可能覆盖它。调用方不得释放该指针。
BR_API const char *br_last_error(void) BR_NOEXCEPT;

/**
 * @brief 开始事务
 * @param abi ABI接口版本号
 * @param name_utf8 UTF-8 编码的事务名称
 * @param session 创建的会话句柄
 * @param levels 标高数量
 * @param symbols 可用族类型数量
 * @return int32_t 执行状态码
 */
BR_API int32_t br_begin(int32_t abi, const char *name_utf8, BR_Session *session, int32_t *levels, int32_t *symbols) BR_NOEXCEPT;

/**
 * @brief 获取标高
 * @param session 当前会话句柄
 * @param index 标高索引,0-based
 * @param level 标高结构体
 * @return int32_t 执行状态码
 */
BR_API int32_t br_level(BR_Session session, int32_t index, BR_Level *level) BR_NOEXCEPT;

/**
 * @brief 获取族类型
 * @param session 当前会话句柄
 * @param index 族类型索引
 * @param symbol 族类型信息。两个 UTF-16 字符串由原生层持有，br_close 后失效。
 * @return int32_t 执行状态码
 */
BR_API int32_t br_symbol(BR_Session session, int32_t index, BR_Symbol *symbol) BR_NOEXCEPT;

// 只创建会话内的类型。实际截面延迟至提交时按需获取或创建。
BR_API int32_t br_rectangular_symbol(BR_Session session, int32_t category, int32_t width_mm, int32_t height_mm,
                                     BR_Symbol *symbol) BR_NOEXCEPT;
BR_API int32_t br_set_material(BR_Session session, BR_Id instance, int32_t material) BR_NOEXCEPT;

// 显式选择重建模式。在同一事务内用新构件替换已确认的上一批，禁止空批次清除。
BR_API int32_t br_frame_count(BR_Session session, int32_t *count) BR_NOEXCEPT;
BR_API int32_t br_prepare_frame(BR_Session session, int32_t expected_count) BR_NOEXCEPT;

// 预览不修改工程。暂存后需调用 br_commit，不能与其他构件的创建混用。
BR_API int32_t br_preview_braces(BR_Session session, const BR_BraceOptions *options, BR_BracePreview *preview) BR_NOEXCEPT;
BR_API int32_t br_stage_braces(BR_Session session, BR_Id preview_id) BR_NOEXCEPT;

/**
 * @brief 创建结构柱
 * @param session 会话句柄
 * @param point 柱的平面放置位置
 * @param symbol 柱族类型id
 * @param level 初始放置标高id
 * @param instance 新创建的临时实例id
 * @return int32_t 执行状态码
 */
BR_API int32_t br_new_column(BR_Session session, BR_Point point, BR_Id symbol, BR_Id level, BR_Id *instance) BR_NOEXCEPT;

/**
 * @brief 创建梁和支撑
 * @param session 会话句柄
 * @param start 起始点
 * @param end 结束点
 * @param symbol 框架族类型id
 * @param level 放置标高id
 * @param kind 梁或支撑
 * @param instance 实例id
 * @return int32_t 执行状态码
 */
BR_API int32_t br_new_framing(BR_Session session, BR_Point start, BR_Point end, BR_Id symbol, BR_Id level, int32_t kind,
                              BR_Id *instance) BR_NOEXCEPT;

/**
 * @brief 设置标高参数
 * @param session 会话句柄
 * @param instance 待修改的构件实例id
 * @param parameter 参数编号
 * @param level 目标标高id
 * @return int32_t 执行状态码
 */
BR_API int32_t br_set_level(BR_Session session, BR_Id instance, int64_t parameter, BR_Id level) BR_NOEXCEPT;

/**
 * @brief 设置偏移参数
 * @param session 会话句柄
 * @param instance 待修改的构件实例id
 * @param parameter 偏移参数编号
 * @param feet 偏移量,单位英尺
 * @return int32_t 执行状态码
 */
BR_API int32_t br_set_offset(BR_Session session, BR_Id instance, int64_t parameter, double feet) BR_NOEXCEPT;

/**
 * @brief 提交暂存构件。只有此调用写入工程。空事务也可成功，调用方应单独核对构件数量。
 * @param session 会话句柄
 * @return int32_t 执行状态码
 */
BR_API int32_t br_commit(BR_Session session) BR_NOEXCEPT;

/**
 * @brief 在 br_commit 成功后、br_close 前获取构件实例的业务键
 * @param session 会话句柄
 * @param instance 临时实例id
 * @param key BIMBase业务键
 * @return int32_t 执行状态码
 */
BR_API int32_t br_instance_key(BR_Session session, BR_Id instance, BR_Key *key) BR_NOEXCEPT;

/**
 * @brief 回滚事务
 * @param session 会话句柄
 * @return int32_t 执行状态码
 */
BR_API int32_t br_rollback(BR_Session session) BR_NOEXCEPT;

/**
 * @brief 关闭会话并丢弃未提交的构件。即使出现错误、发生回滚或切换工程，也应关闭已打开的会话。
 * @param session 会话句柄
 * @return int32_t 执行状态码
 */
BR_API int32_t br_close(BR_Session session) BR_NOEXCEPT;

#ifdef __cplusplus
}
#endif
