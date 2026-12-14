#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef BR_EXPORTS
#define BR_API __declspec(dllexport)
#else
#define BR_API __declspec(dllimport)
#endif
#ifdef __cplusplus
#define BR_NOEXCEPT noexcept
extern "C" {
#else
#define BR_NOEXCEPT
#endif

enum { BR_ABI_VERSION = 1 };
enum { BR_OK = 0, BR_FAILED = 1, BR_ROLLBACK_UNCONFIRMED = 2 };
enum { BR_COLUMNS = 1, BR_FRAMING = 2 };
// StructuralType (Int32) and BuiltInParameter (Int64) in Revit 2027.
enum { BR_BEAM = 1, BR_BRACE = 2, BR_COLUMN = 3 };
#define BR_BASE_LEVEL (-1001350LL)
#define BR_TOP_LEVEL (-1001351LL)
#define BR_BASE_OFFSET (-1001357LL)
#define BR_TOP_OFFSET (-1001358LL)
#define BR_REFERENCE_LEVEL (-1001383LL)

typedef uint64_t BR_Session;
typedef int64_t BR_Id;

#pragma pack(push, 8)
typedef struct BR_Point {
    double x, y, z;
} BR_Point;

typedef struct BR_Key {
    int64_t class_id, data_id;
} BR_Key;

typedef struct BR_Level {
    BR_Id id;
    double elevation;
} BR_Level;

typedef struct BR_Symbol {
    BR_Id id, family_id;
    BR_Key section;
    const wchar_t *family_name, *name;  // Borrowed UTF-16 until br_close.
    int32_t category;
} BR_Symbol;
#pragma pack(pop)

// Windows x64. All lengths are in feet. All calls run on the BIMBase main thread.
// On failure, copy the thread's borrowed UTF-8 diagnostic before the next call.
BR_API const char* br_last_error(void) BR_NOEXCEPT;

// One command transaction at a time. IDs are local to this session. Indices are zero-based.
BR_API int32_t br_begin(int32_t abi, const char* name_utf8, BR_Session* session, int32_t* levels, int32_t* symbols) BR_NOEXCEPT;
BR_API int32_t br_level(BR_Session session, int32_t index, BR_Level* level) BR_NOEXCEPT;
BR_API int32_t br_symbol(BR_Session session, int32_t index, BR_Symbol* symbol) BR_NOEXCEPT;

BR_API int32_t br_new_column(BR_Session session, BR_Point point, BR_Id symbol, BR_Id level, BR_Id* instance) BR_NOEXCEPT;
BR_API int32_t br_new_framing(BR_Session session, BR_Point start, BR_Point end, BR_Id symbol, BR_Id level, int32_t kind,
                              BR_Id* instance) BR_NOEXCEPT;
BR_API int32_t br_set_level(BR_Session session, BR_Id instance, int64_t parameter, BR_Id level) BR_NOEXCEPT;
BR_API int32_t br_set_offset(BR_Session session, BR_Id instance, int64_t parameter, double feet) BR_NOEXCEPT;

// Only commit writes to KIT. Look up resulting business keys before closing.
BR_API int32_t br_commit(BR_Session session) BR_NOEXCEPT;
BR_API int32_t br_instance_key(BR_Session session, BR_Id instance, BR_Key* key) BR_NOEXCEPT;
BR_API int32_t br_rollback(BR_Session session) BR_NOEXCEPT;
// Always close, including after errors or a project switch. Discards pending changes.
BR_API int32_t br_close(BR_Session session) BR_NOEXCEPT;

#ifdef __cplusplus
}
#endif
