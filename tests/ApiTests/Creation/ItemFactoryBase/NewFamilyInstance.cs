using System;
using BIMBase.Structure.DB;
using BIMBase.Structure.DB.Structure;
using BIMBase.Structure.Exceptions;
using ItemFactoryBase = BIMBase.Structure.Creation.ItemFactoryBase;

namespace BIMBase.Revit.ApiTests;

/// <summary>点式结构柱用例。需要至少一个可用的结构模型层。</summary>
public static class ColumnPlacementCases
{
    private const double MmPerFoot = 304.8;

    /// <summary>在最高结构层放置一根默认通层柱和一根显式约束柱，共用截面并回读各自的业务键。</summary>
    /// <param name="log">测试管理器提供的输出回调。</param>
    [ApiTest("Creation.ItemFactoryBase.NewFamilyInstance.Column", "竖直柱默认层高、端部偏移和业务键（写入两根柱）")]
    public static void Create(Action<string> log)
    {
        bool committed = false;
        try
        {
            using var tx = Transaction.Start("API 测试 · 点式结构柱");
            var doc = tx.Document;
            var storey = HighestStorey(doc);
            var symbol = doc.Create.RectangularFamilySymbol(StructuralCategory.Columns, 400, 400);
            var a = new Point3(1000 / MmPerFoot, 2000 / MmPerFoot, 0);
            var b = new Point3(7000 / MmPerFoot, a.Y, storey.Top.Elevation);

            // 通过派生类和声明类各调用一次。第一根不补任何约束，验证直接提交。
            var first = doc.Create.NewFamilyInstance(a, symbol, storey.Base, StructuralType.Column);
            ItemFactoryBase factory = doc.Create;
            var second = factory.NewFamilyInstance(b, symbol, storey.Top, StructuralType.Column);
            doc.SetLevel(second.Id, StructuralParameter.BaseLevel, storey.Base.Id);
            doc.SetLevel(second.Id, StructuralParameter.TopLevel, storey.Top.Id);
            double inset = storey.Height / 10;
            doc.SetOffset(second.Id, StructuralParameter.BaseOffset, inset);
            doc.SetOffset(second.Id, StructuralParameter.TopOffset, -inset);

            CheckSnapshot(first, a, symbol, storey.Base);
            CheckSnapshot(second, b, symbol, storey.Top);
            if (first.Id == second.Id)
                throw new InvalidOperationException("两根柱共用了临时实例 ID。");
            Expect<InteropException>(() => doc.GetInstanceKey(first.Id), "only after commit");

            tx.Commit();
            committed = true;
            var firstKey = doc.GetInstanceKey(first.Id);
            var secondKey = doc.GetInstanceKey(second.Id);
            if (firstKey == default || secondKey == default || firstKey == secondKey || doc.GetInstanceKey(first.Id) != firstKey)
                throw new InvalidOperationException("构件业务键为空、重复或回读不一致。");
            log($"结构层 {storey.Number}，400 × 400 mm。柱 A (1000, 2000) mm，通层，键 {firstKey}。");
            log($"柱 B (7000, 2000) mm，上下各内缩 {inset * MmPerFoot:F2} mm，键 {secondKey}。可一次撤销两根柱。");
        }
        catch (Exception ex) when (committed)
        {
            throw new InvalidOperationException("柱已经提交，后续回读失败。请先检查工程再重跑。", ex);
        }
        catch (InteropException ex) when (ex.RollbackUnconfirmed)
        {
            throw new InvalidOperationException("无法确认柱写入是否已回滚，请先检查工程。", ex);
        }
    }

    /// <summary>用独立事务检查无效输入、跨会话引用、首次失败保护和柱端约束，均不保留构件。</summary>
    /// <param name="log">测试管理器提供的输出回调。</param>
    [ApiTest("Creation.ItemFactoryBase.NewFamilyInstance.Validation", "点式柱输入校验、会话归属和约束（回滚）")]
    public static void Validate(Action<string> log)
    {
        var point = new Point3(1, 2, 0);
        Level previous;
        FamilySymbol oldSymbol;
        using (var tx = Transaction.Start("API 测试 · 回滚点式柱"))
        {
            var doc = tx.Document;
            previous = HighestStorey(doc).Base;
            oldSymbol = doc.Create.RectangularFamilySymbol(StructuralCategory.Columns, 400, 400);
            var column = doc.Create.NewFamilyInstance(point, oldSymbol, previous, StructuralType.Column);
            tx.RollBack();
            Expect<InteropException>(() => doc.GetInstanceKey(column.Id), "only after commit");
        }

        Check<ArgumentNullException>("symbol", (d, s, l) => d.Create.NewFamilyInstance(point, null, l, StructuralType.Column));
        Check<ArgumentNullException>("level", (d, s, l) => d.Create.NewFamilyInstance(point, s, null, StructuralType.Column));
        Check<ArgumentException>("symbol", (d, s, l) => d.Create.NewFamilyInstance(point, oldSymbol, l, StructuralType.Column));
        Check<ArgumentException>("level", (d, s, l) => d.Create.NewFamilyInstance(point, s, previous, StructuralType.Column));
        Check<ArgumentException>("symbol", (d, s, l) => d.Create.NewFamilyInstance(point,
            d.Create.RectangularFamilySymbol(StructuralCategory.Framing, 300, 500), l, StructuralType.Column));
        Check<ArgumentOutOfRangeException>("structuralType", (d, s, l) => d.Create.NewFamilyInstance(point, s, l, StructuralType.Beam));
        Check<ArgumentException>("location", (d, s, l) =>
            d.Create.NewFamilyInstance(new Point3(double.NaN, 0, 0), s, l, StructuralType.Column));
        Check<InteropException>("zero-Z", (d, s, l) =>
            d.Create.NewFamilyInstance(new Point3(0, 0, Math.Abs(l.Elevation) + 1), s, l, StructuralType.Column));

        using (var tx = Transaction.Start("API 测试 · 独立层顶缺少柱底"))
        {
            var doc = tx.Document;
            var symbol = doc.Create.RectangularFamilySymbol(StructuralCategory.Columns, 400, 400);
            doc.Create.NewFamilyInstance(point, symbol, HighestStorey(doc).Top, StructuralType.Column);
            Expect<InteropException>(tx.Commit, "adjacent base and top levels");
            tx.RollBack();
        }
        using (var tx = Transaction.Start("API 测试 · 偏移后柱顶低于柱底"))
        {
            var doc = tx.Document;
            var storey = HighestStorey(doc);
            var symbol = doc.Create.RectangularFamilySymbol(StructuralCategory.Columns, 400, 400);
            var column = doc.Create.NewFamilyInstance(point, symbol, storey.Base, StructuralType.Column);
            doc.SetOffset(column.Id, StructuralParameter.TopOffset, -2 * storey.Height);
            Expect<InteropException>(tx.Commit, "Column top must be above its base");
            tx.RollBack();
        }
        log("回滚、空参数、过期目录、类别、用途、坐标、独立层顶及偏移后柱高检查通过。");

        void Check<T>(string diagnostic, Action<Document, FamilySymbol, Level> operation) where T : Exception
        {
            using var tx = Transaction.Start("API 测试 · 点式柱输入校验");
            var doc = tx.Document;
            var level = HighestStorey(doc).Base;
            var symbol = doc.Create.RectangularFamilySymbol(StructuralCategory.Columns, 400, 400);
            var failure = Expect<T>(() => operation(doc, symbol, level), diagnostic);
            var blocked = Expect<InvalidOperationException>(tx.Commit, "事务已中止");
            if (!ReferenceEquals(blocked.InnerException, failure))
                throw new InvalidOperationException("事务未保留首次写入失败。");
            tx.RollBack();
        }
    }

    private static StoreyInfo HighestStorey(Document doc) => doc.Storeys.Count > 0
        ? doc.Storeys[doc.Storeys.Count - 1]
        : throw new InvalidOperationException("请在有结构模型层的可编辑工程副本中运行。");

    private static void CheckSnapshot(FamilyInstance column, Point3 location, FamilySymbol symbol, Level level)
    {
        if (column.Id <= 0 || column.Location != location || column.Curve != null || column.StructuralType != StructuralType.Column ||
            column.Symbol != symbol || column.Level != level || column.LevelId != level.Id)
            throw new InvalidOperationException("柱实例的身份、放置点或创建参数快照不正确。");
    }

    private static T Expect<T>(Action operation, string diagnostic) where T : Exception
    {
        try { operation(); }
        catch (Exception ex) when (ex.GetType() == typeof(T) && ex is not InteropException { RollbackUnconfirmed: true })
        {
            if (ex is ArgumentException arg ? arg.ParamName != diagnostic : !ex.Message.Contains(diagnostic))
                throw new InvalidOperationException($"失败原因与预期的 {diagnostic} 不符。", ex);
            return (T)ex;
        }
        throw new InvalidOperationException($"未抛出预期的 {typeof(T).Name}（{diagnostic}）。");
    }
}
