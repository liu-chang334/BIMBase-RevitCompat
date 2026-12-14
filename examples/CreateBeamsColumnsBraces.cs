// 将此文件加入已有的 BIMBase .NET 10 宿主项目。在主线程的命令回调里调用 CreateDefaultFrame。
// 会实际写入当前工程。示例采用最低一层、第一种柱和框架截面，间距为 20 ft。
using System;
using System.Collections.Generic;
using System.Linq;
using BIMBase.Revit.Interop;

namespace BIMBase.Revit.Examples;

public static class CreateBeamsColumnsBraces
{
    public static BusinessKey[] CreateDefaultFrame()
    {
        using var tx = StructuralTransaction.Start("CreateBeamsColumnsBraces");
        if (tx.Levels.Count < 2)
            throw new InvalidOperationException("需要至少一个结构楼层及其顶标高。");

        long SelectSymbol(string category) =>
            tx.Symbols.FirstOrDefault(s => s.CategoryName == category)?.Id
            ?? throw new InvalidOperationException($"工程中缺少可用截面，类别为 {category}。");

        long column = SelectSymbol("Structural Columns");
        long framing = SelectSymbol("Structural Framing");
        LevelInfo lower = tx.Levels[0], upper = tx.Levels[1];
        double middle = (lower.Elevation + upper.Elevation) / 2;
        var points = new Point3[] { new(0, 0, 0), new(20, 0, 0), new(0, 20, 0), new(20, 20, 0) };
        var spans = new[] { (0, 1), (0, 2), (1, 3), (2, 3) };
        var ids = new List<long>();

        foreach (var (i, j) in spans)
        {
            Point3 a = points[i], b = points[j];
            var apex = new Point3((a.X + b.X) / 2, (a.Y + b.Y) / 2, upper.Elevation);
            foreach (var p in new[] { a, b })
            {
                long brace = tx.NewFraming(p with { Z = middle }, apex, framing, lower.Id, StructuralKind.Brace);
                tx.SetLevel(brace, StructuralParameter.ReferenceLevel, upper.Id);
                ids.Add(brace);
            }
        }

        foreach (var (i, j) in spans)
            ids.Add(tx.NewFraming(points[i] with { Z = upper.Elevation }, points[j] with { Z = upper.Elevation },
                                  framing, upper.Id, StructuralKind.Beam));

        foreach (Point3 p in points)
        {
            long id = tx.NewColumn(p, column, upper.Id);
            tx.SetLevel(id, StructuralParameter.BaseLevel, lower.Id);
            tx.SetLevel(id, StructuralParameter.TopLevel, upper.Id);
            tx.SetOffset(id, StructuralParameter.TopOffset, 0);
            tx.SetOffset(id, StructuralParameter.BaseOffset, 0);
            ids.Add(id);
        }

        tx.Commit();
        return ids.Select(tx.GetInstanceKey).ToArray();
    }
}
