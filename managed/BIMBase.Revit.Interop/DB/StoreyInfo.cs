namespace BIMBase.Structure.DB;

/// <summary>由真实结构楼层生成的快照。相邻楼层可通过顶、底标高 ID 判断是否连续。</summary>
/// <param name="Number">BIMBase 物理楼层号，与目录下标分开使用。</param>
/// <param name="Base">楼层底部的标高快照。</param>
/// <param name="Top">楼层顶部的标高快照，连续楼层可与紧邻上方楼层的层底共用。</param>
/// <param name="Height">结构楼层的层高，单位为英尺。</param>
public readonly record struct StoreyInfo(int Number, LevelInfo Base, LevelInfo Top, double Height);
