using System;
using System.Linq;
using BIMBase.Structure.DB;
using BIMBase.Structure.Exceptions;

namespace BIMBase.Revit.ApiTests;

/// <summary>真实工程写入测试。每次成功执行保留一个统一标高，可在宿主中撤销。</summary>
public static class LevelCases
{
    private const double MmPerFoot = 304.8;
    private const double StepMm = 3600;

    /// <summary>创建并重新读取统一标高，检查原标高及结构楼层边界。</summary>
    [ApiTest("DB.Level.Create", "创建统一标高并回读（写入工程）")]
    public static void Create(Action<string> log)
    {
        double targetMm;
        double[] before;
        (int, double, double, double)[] storeys;
        bool committed = false;
        try
        {
            using (var tx = Transaction.Start("API 测试 · Level.Create"))
            {
                Document doc = tx.Document;
                before = Elevations(doc);
                storeys = Storeys(doc);

                // 目录包含楼层边界。选择未被占用的整层高程，方便 BRR 连续执行。
                targetMm = StepMm;
                foreach (double mm in before)
                    if (Math.Abs(mm - targetMm) <= 0.03)
                        targetMm += StepMm;

                log($"原标高 {before.Length} 条，结构楼层 {storeys.Length} 层，目标 {targetMm} mm。");
                Level level = Level.Create(doc, targetMm / MmPerFoot);
                if (level.Id <= 0 || Math.Abs(level.Elevation * MmPerFoot - targetMm) > 0.01)
                    throw new InvalidOperationException("暂存标高返回的 ID 或高程不正确。");

                log($"已暂存，当前会话 ID 为 {level.Id}。");
                tx.Commit();
                committed = true;
            }

            // Document.Levels 是初始快照。必须关闭原会话后重开，不能跨会话比较临时 ID。
            log("已提交，正在新会话中核对工程。");
            using var check = Transaction.Start("API 测试 · 回读标高");
            var actual = Elevations(check.Document);
            var expected = before.Concat(new[] { targetMm }).OrderBy(x => x).ToArray();
            if (actual.Length != expected.Length || actual.Where((mm, i) => Math.Abs(mm - expected[i]) > 0.01).Any())
                throw new InvalidOperationException($"标高目录不符，期望 {expected.Length} 条，实际 {actual.Length} 条。");
            if (!storeys.SequenceEqual(Storeys(check.Document)))
                throw new InvalidOperationException("结构楼层的数量、层号、边界或层高发生变化。");
            check.RollBack();
            log($"回读通过，新增 {targetMm} mm 统一标高，原标高和结构楼层保持不变。可撤销本次创建。");
        }
        catch (Exception ex) when (committed)
        {
            throw new InvalidOperationException("标高已经提交，但后续验证失败。请检查工程，避免直接重跑。", ex);
        }
        catch (InteropException ex) when (ex.RollbackUnconfirmed)
        {
            throw new InvalidOperationException("无法确认回滚，请先检查工程状态，避免直接重跑。", ex);
        }
    }

    private static double[] Elevations(Document doc) =>
        doc.Levels.Select(x => x.Elevation * MmPerFoot).OrderBy(mm => mm).ToArray();

    private static (int, double, double, double)[] Storeys(Document doc) =>
        doc.Storeys.Select(x => (x.Number, x.Base.Elevation, x.Top.Elevation, x.Height)).ToArray();
}
