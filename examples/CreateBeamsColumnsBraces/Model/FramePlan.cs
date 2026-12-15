using System;
using System.Collections.Generic;
using BIMBase.Structure.DB;
using BIMBase.Structure.DB.Structure;
using static BIMBase.Revit.Examples.CreateBeamsColumnsBraces;

namespace BIMBase.Revit.Examples;

// 预览和提交共用同一批绝对坐标。此处不调用 KIT，也不创建事务。
internal sealed class FramePlan
{
    public readonly List<(StructuralKind Kind, int Floor, Point3 Start, Point3 End)> Members;
    public string Counts { get; }

    public FramePlan(FrameOptions options)
    {
        options.Validate();
        Counts = $"柱 {options.ColumnCount} 根，梁 {options.BeamCount} 根";
        if (options.IncludeBraces)
            Counts += $"，支撑 {options.BraceCount} 根";

        var points = new Point3[options.XCount, options.YCount];
        for (int x = 0; x < options.XCount; ++x)
            for (int y = 0; y < options.YCount; ++y)
                points[x, y] = new Point3(x * options.SpacingFeet, y * options.SpacingFeet, 0);

        var spans = new List<(Point3 Start, Point3 End)>();
        for (int y = 0; y < options.YCount; ++y)
        {
            for (int x = 0; x < options.XCount; ++x)
            {
                if (x + 1 < options.XCount)
                    spans.Add((points[x, y], points[x + 1, y]));
                if (y + 1 < options.YCount)
                    spans.Add((points[x, y], points[x, y + 1]));
            }
        }

        int expected = options.ColumnCount + options.BeamCount + options.BraceCount;
        Members = new List<(StructuralKind, int, Point3, Point3)>(expected);
        for (int floor = 0; floor < options.Floors; ++floor)
        {
            var storey = options.Storeys[floor];
            double bottom = storey.Base.Elevation, top = storey.Top.Elevation;
            double middle = (bottom + top) / 2;

            // 保留原示例的业务键顺序。每层先支撑、再梁、最后柱。
            if (options.IncludeBraces)
            {
                foreach (var (a, b) in spans)
                {
                    var peak = new Point3((a.X + b.X) / 2, (a.Y + b.Y) / 2, top);
                    Members.Add((StructuralKind.Brace, floor, At(a, middle), peak));
                    Members.Add((StructuralKind.Brace, floor, At(b, middle), peak));
                }
            }
            foreach (var (a, b) in spans)
                Members.Add((StructuralKind.Beam, floor, At(a, top), At(b, top)));
            foreach (Point3 p in points)
                Members.Add((StructuralKind.Column, floor, At(p, bottom), At(p, top)));
        }
        if (Members.Count != expected)
            throw new InvalidOperationException($"预计 {expected} 个构件，实际布置 {Members.Count} 个，已取消提交。");
    }

    private static Point3 At(Point3 p, double z) => new Point3(p.X, p.Y, z);
}
