using System;
using System.Runtime.InteropServices;
using BIMBase.Structure.DB;
using BIMBase.Structure.DB.Structure;

namespace BIMBase.Structure.Interop;

/// <remarks>文档接口负责读取目录、设置构件参数、准备框架替换及查询已提交实例。</remarks>
internal static partial class NativeMethods
{
    /// <summary>结构柱截面类别，对应 BR_COLUMNS。</summary>
    internal const int Columns = 1;

    /// <summary>梁与支撑共用的框架截面类别，对应 BR_FRAMING。</summary>
    internal const int Framing = 2;

    /// <summary>对应 BR_Level 的标高条目，层底记录同时提供所属楼层信息。</summary>
    [StructLayout(LayoutKind.Sequential, Pack = 8)]
    internal struct LevelData
    {
        /// <summary>标高在当前会话中的 ID。</summary>
        internal long Id;

        /// <summary><c>Elevation</c> 为绝对高程，<c>Height</c> 为层高，均以英尺计。独立层顶及统一标高的层高为 0。</summary>
        internal double Elevation, Height;

        /// <summary>层底记录对应的物理楼层号，独立层顶及统一标高填 0。</summary>
        internal int Number;
    }

    /// <summary>对应 BR_FamilySymbol 的原生族类型条目。名称指针借用到会话关闭为止。</summary>
    [StructLayout(LayoutKind.Sequential, Pack = 8)]
    internal struct FamilySymbol
    {
        /// <summary><c>Id</c> 用于选定类型，<c>FamilyId</c> 用于同族分组，二者均为会话内标识。</summary>
        internal long Id, FamilyId;

        /// <summary>工程标准截面的业务键，临时矩形类型的两个 ID 均为 0。</summary>
        internal BusinessKey Section;

        /// <summary><c>FamilyName</c> 指向族名，<c>Name</c> 指向具体类型名，均为原生层持有的 UTF-16 字符串。</summary>
        internal IntPtr FamilyName, Name;

        /// <summary>原生截面类别编号，区分结构柱和结构框架。</summary>
        internal int Category;

        /// <summary><c>Width</c> 和 <c>Height</c> 分别为截面包围盒的宽度和高度，单位为英尺。</summary>
        internal double Width, Height;
    }

    /// <summary>读取指定目录位置的标高及楼层数据。</summary>
    /// <param name="session">当前事务的原生会话句柄。</param>
    /// <param name="index">从 0 开始的标高目录下标。</param>
    /// <param name="level">成功时输出该标高的 ID、高程和对应的楼层信息。</param>
    /// <returns>原生状态码，0 表示成功，非零时需读取当前线程的诊断。</returns>
    [LibraryImport(Library, EntryPoint = "br_level")]
    internal static partial int Level(ulong session, int index, out LevelData level);

    /// <summary>按绝对高程暂存统一标高，提交时写入工程。</summary>
    /// <param name="session">可写会话句柄。</param>
    /// <param name="elevation">工程高程，单位为英尺。</param>
    /// <param name="level">标高的会话 ID 和英尺高程，层高和楼层号为零。</param>
    /// <returns>原生状态码，非零时应立即复制诊断。</returns>
    [LibraryImport(Library, EntryPoint = "br_create_level")]
    internal static partial int CreateLevel(ulong session, double elevation, out LevelData level);

    /// <summary>读取指定目录位置的原生族类型。</summary>
    /// <param name="session">当前事务的原生会话句柄。</param>
    /// <param name="index">从 0 开始的族类型目录下标。</param>
    /// <param name="familySymbol">成功时输出类型条目，调用方需在关闭会话前复制名称。</param>
    /// <returns>原生状态码，0 表示成功，非零时需读取当前线程的诊断。</returns>
    [LibraryImport(Library, EntryPoint = "br_symbol")]
    internal static partial int GetFamilySymbol(ulong session, int index, out FamilySymbol familySymbol);

    /// <summary>暂存构件的材料选项。</summary>
    /// <param name="session">当前可写事务的会话句柄。</param>
    /// <param name="instance">本事务中暂存构件的临时实例 ID。</param>
    /// <param name="material">选定的材料等级或随楼层选项。</param>
    /// <returns>原生状态码，0 表示成功，2 表示无法确认回滚，其他非零值表示失败。</returns>
    [LibraryImport(Library, EntryPoint = "br_set_material")]
    internal static partial int SetMaterial(ulong session, long instance, StructuralMaterial material);

    /// <summary>按当前事务的工程快照统计可替换的框架构件。</summary>
    /// <param name="session">尚未提交的会话句柄。</param>
    /// <param name="count">输出带有效重建标记的柱、梁和独立支撑数量。</param>
    /// <returns>原生状态码，0 表示成功，非零时需读取当前线程的诊断。</returns>
    [LibraryImport(Library, EntryPoint = "br_frame_count")]
    internal static partial int FrameCount(ulong session, out int count);

    /// <summary>在添加新构件前启用框架替换模式，提交时复查快照。</summary>
    /// <param name="session">已取得框架数量且尚未暂存其他写入的会话句柄。</param>
    /// <param name="confirmedCount">调用方确认的原框架构件总数，允许为 0。</param>
    /// <returns>原生状态码，0 表示成功，2 表示无法确认回滚，其他非零值表示失败。</returns>
    [LibraryImport(Library, EntryPoint = "br_prepare_frame")]
    internal static partial int PrepareFrame(ulong session, int confirmedCount);

    /// <summary>修改暂存柱的端部约束或支撑的参考标高。</summary>
    /// <param name="session">当前可写事务的会话句柄。</param>
    /// <param name="instance">柱或支撑的临时实例 ID。</param>
    /// <param name="parameter">柱底、柱顶或支撑参考标高的参数编号。</param>
    /// <param name="level">目标标高在本会话中的 ID。</param>
    /// <returns>原生状态码，0 表示成功，2 表示无法确认回滚，其他非零值表示失败。</returns>
    [LibraryImport(Library, EntryPoint = "br_set_level")]
    internal static partial int SetLevel(ulong session, long instance, StructuralParameter parameter, long level);

    /// <summary>修改暂存柱一端相对约束标高的偏移。</summary>
    /// <param name="session">当前可写事务的会话句柄。</param>
    /// <param name="instance">柱的临时实例 ID。</param>
    /// <param name="parameter">柱底或柱顶偏移的参数编号。</param>
    /// <param name="feet">沿 Z 轴的有符号偏移量，单位为英尺。</param>
    /// <returns>原生状态码，0 表示成功，2 表示无法确认回滚，其他非零值表示失败。</returns>
    [LibraryImport(Library, EntryPoint = "br_set_offset")]
    internal static partial int SetOffset(ulong session, long instance, StructuralParameter parameter, double feet);

    /// <summary>复核已提交实例的原生身份后返回工程业务键。</summary>
    /// <param name="session">提交成功且尚未关闭的会话句柄。</param>
    /// <param name="instance">创建构件时返回的临时实例 ID。</param>
    /// <param name="key">成功时输出构件本身的业务键。</param>
    /// <returns>原生状态码，0 表示成功，非零时需读取当前线程的诊断。</returns>
    [LibraryImport(Library, EntryPoint = "br_instance_key")]
    internal static partial int InstanceKey(ulong session, long instance, out BusinessKey key);
}
