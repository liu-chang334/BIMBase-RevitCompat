using System;
using System.Collections.Generic;
using BIMBase.Structure.DB;
using BIMBase.Structure.Exceptions;

namespace BIMBase.Revit.ApiTests;

/// <summary>在测试工程中创建轴线。每个写入用例只提交一个撤销组。</summary>
public static partial class GridCases
{
    private const double MmPerFoot = 304.8;
    private const double ToleranceMm = 0.01;

    /// <summary>检查非零高程、斜向直线的端点顺序和中文轴号。</summary>
    [ApiTest("DB.Grid.Create.Line", "创建斜向直线轴线并回读（写入 1 根）")]
    public static void CreateLine(Action<string> log)
    {
        RunCreation(log, "直线轴线", 1, doc =>
        {
            var line = Line.CreateBound(Mm(12000, -1000, 1500), Mm(-2000, 6000, 1500));
            var grid = Grid.Create(doc, line);
            var name = "直" + BatchId();
            grid.Name = name;
            return new[] { (grid, name, (Curve)line) };
        });
    }

    /// <summary>输入点偏离弧长中点，核对回读的是上半圆和正确的半程点。</summary>
    [ApiTest("DB.Grid.Create.Arc", "创建圆弧轴线并检查弧向（写入 1 根）")]
    public static void CreateArc(Action<string> log)
    {
        RunCreation(log, "圆弧轴线", 1, doc =>
        {
            var start = Mm(-5000, 0);
            var end = Mm(5000, 0);
            var grid = Grid.Create(doc, Arc.Create(start, end, Mm(-3000, 4000)));
            var name = "弧" + BatchId();
            grid.Name = name;
            var expected = Arc.Create(start, end, Mm(0, 5000));
            return new[] { (grid, name, (Curve)expected) };
        });
    }

    /// <summary>每个方向只命名首根，检查后续轴号、各自的基线和整组提交。</summary>
    [ApiTest("DB.Grid.Create.Orthogonal", "创建 3 × 3 正交轴网并检查续号（写入 6 根）")]
    public static void CreateOrthogonal(Action<string> log)
    {
        RunCreation(log, "正交轴网", 6, doc =>
        {
            var rows = new List<(Grid, string, Curve)>();
            string batch = BatchId();
            foreach (string direction in new[] { "X", "Y" })
            {
                for (int i = 0; i < 3; ++i)
                {
                    double offset = i * 6000;
                    var line = direction == "X"
                        ? Line.CreateBound(Mm(offset, -2000), Mm(offset, 14000))
                        : Line.CreateBound(Mm(-2000, offset), Mm(14000, offset));
                    var grid = Grid.Create(doc, line);
                    string name = $"{batch}{direction}{i + 1:00}";
                    if (i == 0)
                        grid.Name = name;
                    rows.Add((grid, name, line));
                }
            }
            return rows;
        });
    }

    // 几何固定便于对照，轴号分批以便 BRR 重跑。验收图形前应撤销上次同一用例的结果。
    private static string BatchId() => Guid.NewGuid().ToString("N").Substring(0, 6).ToUpperInvariant();

    private static Point3 Mm(double x, double y, double z = 0) => new(x / MmPerFoot, y / MmPerFoot, z / MmPerFoot);

    private static void RunCreation(Action<string> log, string title, int expectedCount,
        Func<Document, IReadOnlyList<(Grid Grid, string Name, Curve Expected)>> create)
    {
        bool committed = false;
        try
        {
            IReadOnlyList<(Grid Grid, string Name, Curve Expected)> rows;
            using (var tx = Transaction.Start("API 测试 · " + title))
            {
                rows = create(tx.Document);
                if (rows.Count != expectedCount)
                    throw new InvalidOperationException($"期望暂存 {expectedCount} 根轴线，实际 {rows.Count} 根。");
                foreach (var row in rows)
                {
                    CheckGrid(row.Grid, row.Name, row.Expected, "暂存");
                    log($"暂存 {row.Name}，{Format(row.Expected.Start)} → {Format(row.Expected.End)} mm。");
                }
                tx.Commit();
                committed = true;
                // Grid 绑定原会话，必须在 Dispose 前按工程业务键和 GUID 回读。
                foreach (var row in rows)
                    CheckGrid(row.Grid, row.Name, row.Expected, "提交后");
                var first = rows[0];
                Expect<InteropException>(() => first.Grid.Name = first.Name + "改", "提交后改名", "Transaction has ended");
                CheckGrid(first.Grid, first.Name, first.Expected, "拒绝改名后");
            }

            // 新会话不能直接枚举 Grid。通过名称冲突独立核对新轴号已进入工程目录。
            using var check = Transaction.Start("API 测试 · 核对已保存轴号");
            var probe = Grid.Create(check.Document, ProbeLine());
            ExpectDuplicate(probe, rows[0].Name);
            check.RollBack();
            log($"已回读 {rows.Count} 根轴线，新会话确认轴号 {rows[0].Name} 已占用。可一次撤销本组。");
        }
        catch (Exception ex) when (committed)
        {
            throw new InvalidOperationException("轴线已经提交，但后续验证失败。请检查工程，避免直接重跑。", ex);
        }
        catch (InteropException ex) when (ex.RollbackUnconfirmed)
        {
            throw new InvalidOperationException("无法确认轴线回滚，请检查工程后再决定是否重跑。", ex);
        }
    }

    private static void CheckGrid(Grid grid, string name, Curve expected, string stage)
    {
        string actualName = grid.Name;
        if (actualName != name)
            throw new InvalidOperationException($"{stage}轴号不符，期望 {name}，实际 {actualName}。");
        Curve actual = grid.Curve;
        if (grid.IsCurved != (expected is Arc) || actual.GetType() != expected.GetType())
            throw new InvalidOperationException($"{stage}轴线 {name} 的 IsCurved 或 Curve 类型不符。");
        CheckPoint("起点", actual.GetEndPoint(0), expected.Start);
        CheckPoint("终点", actual.GetEndPoint(1), expected.End);
        if (expected is Arc arc)
            CheckPoint("弧长中点", ((Arc)actual).PointOnArc, arc.PointOnArc);

        void CheckPoint(string label, Point3 p, Point3 target)
        {
            double x = p.X - target.X, y = p.Y - target.Y, z = p.Z - target.Z;
            double errorMm = Math.Sqrt(x * x + y * y + z * z) * MmPerFoot;
            if (!(errorMm <= ToleranceMm))
                throw new InvalidOperationException(
                    $"{stage}轴线 {name} 的{label}不符，期望 {Format(target)}，实际 {Format(p)} mm。");
        }
    }

    private static string Format(Point3 p) =>
        $"({p.X * MmPerFoot:F3}, {p.Y * MmPerFoot:F3}, {p.Z * MmPerFoot:F3})";
}
