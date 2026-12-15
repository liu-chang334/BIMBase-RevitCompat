using System;
using BIMBase.Structure.DB;
using BIMBase.Structure.Exceptions;

namespace BIMBase.Revit.ApiTests;

public static partial class GridCases
{
    /// <summary>检查改名释放旧号、同批重名及无效 UTF-16 输入，每次拒绝后独立回滚。</summary>
    [ApiTest("DB.Grid.Name", "轴号改名、重名保护及无效名称（回滚）")]
    public static void Name(Action<string> log)
    {
        using (var tx = Transaction.Start("API 测试 · 轴号"))
        {
            var first = Grid.Create(tx.Document, ProbeLine());
            string original = first.Name;
            if (string.IsNullOrWhiteSpace(original))
                throw new InvalidOperationException("没有自动分配首根轴号。");
            string prefix = "测" + BatchId() + "-";
            Element element = first;
            element.Name = prefix + "009";
            var other = Line.CreateBound(Mm(0, 6000), Mm(12000, 6000));
            var second = Grid.Create(tx.Document, other);
            CheckGrid(second, prefix + "010", other, "自动进位");
            second.Name = original;
            CheckGrid(second, original, other, "复用原轴号后");
            second.Name = original; // 重复设置当前轴号应成功。
            CheckGrid(first, prefix + "009", ProbeLine(), "通过 Element 改名后");
            CheckGrid(second, original, other, "重复设置同一轴号后");
            var failure = ExpectDuplicate(second, first.Name);
            CheckBlocked(failure, () => second.Name = original);
            tx.RollBack();
        }
        log("主轴号读写、009 → 010 进位、旧号复用、同名赋值和草稿重名保护通过。");

        CheckName<ArgumentNullException>(null, "空引用");
        CheckName<ArgumentException>("\u3000 ", "全空白");
        CheckName<ArgumentException>("A\0B", "内嵌空字符");
        CheckName<ArgumentException>("A\nB", "换行符");
        CheckName<ArgumentException>("A\uD800", "未配对的代理项");

        void CheckName<T>(string value, string label) where T : ArgumentException
        {
            using var tx = Transaction.Start("API 测试 · 轴号校验");
            var grid = Grid.Create(tx.Document, ProbeLine());
            var failure = Expect<T>(() => grid.Name = value, label, "value");
            CheckBlocked(failure, () => grid.Name = "有效轴号");
            tx.RollBack();
            log($"已拒绝{label}，事务已回滚。");
        }
    }

    /// <summary>分别检验创建重载的托管校验、原生几何校验和首次写入失败保护。</summary>
    [ApiTest("DB.Grid.InvalidInput", "空参数、非水平及退化几何（不保留轴线）")]
    public static void InvalidInput(Action<string> log)
    {
        var a = Mm(0, 0);
        var b = Mm(6000, 0);
        var arc = Arc.Create(a, b, Mm(3000, 3000));
        Expect<ArgumentNullException>(() => Grid.Create(null, ProbeLine()), "空文档（直线）", "document");
        Expect<ArgumentNullException>(() => Grid.Create(null, arc), "空文档（圆弧）", "document");
        Check<ArgumentNullException>("空直线", d => Grid.Create(d, (Line)null), "line");
        Check<ArgumentNullException>("空圆弧", d => Grid.Create(d, (Arc)null), "arc");
        var sloping = Line.CreateBound(a, Mm(6000, 0, 100));
        var tilted = Arc.Create(a, b, Mm(3000, 3000, 100));
        Check<ArgumentException>("两端高程不同", d => Grid.Create(d, sloping), "line");
        Check<ArgumentException>("仅弧上点高程不同", d => Grid.Create(d, tilted), "arc");
        var shortLine = Line.CreateBound(a, Mm(0.005, 0));
        var collinear = Arc.Create(a, b, Mm(3000, 0));
        Check<InteropException>("短于容差的直线", d => Grid.Create(d, shortLine), "degenerate grid line");
        Check<InteropException>("共线圆弧", d => Grid.Create(d, collinear), "collinear arc points");

        void Check<T>(string label, Action<Document> create, string diagnostic) where T : Exception
        {
            // 每次失败都会使事务中止。只在没有成功暂存任何轴线时测试 Commit 拦截。
            using var tx = Transaction.Start("API 测试 · " + label);
            var failure = Expect<T>(() => create(tx.Document), label, diagnostic);
            CheckBlocked(failure, tx.Commit);
            tx.RollBack();
            log($"已拒绝{label}，提交被首次错误阻止。");
        }
    }

    /// <summary>混合暂存直线与优弧，核对方向、回滚后失效、释放后失效及轴号可重用。</summary>
    [ApiTest("DB.Grid.RollBack", "混合创建、优弧方向及对象有效期（回滚）")]
    public static void RollBack(Action<string> log)
    {
        Grid line, arc;
        string prefix = "回" + BatchId() + "-";
        string name = prefix + "01";
        using (var tx = Transaction.Start("API 测试 · 回滚轴线"))
        {
            line = Grid.Create(tx.Document, ProbeLine());
            line.Name = name;
            var start = Mm(5000, 0, 1200);
            var end = Mm(0, 5000, 1200);
            arc = Grid.Create(tx.Document, Arc.Create(start, end, Mm(0, -5000, 1200)));
            // 顺时针 270° 的半程点位于第三象限，不能只验证两端和半径。
            double v = -5000 / Math.Sqrt(2);
            CheckGrid(arc, prefix + "02", Arc.Create(start, end, Mm(v, v, 1200)), "优弧暂存");
            CheckGrid(line, name, ProbeLine(), "混合暂存");
            tx.RollBack();
            const string expired = "No grids in the current transaction";
            Expect<InteropException>(() => _ = line.Name, "回滚后读取轴号", expired);
            Expect<InteropException>(() => _ = arc.Curve, "回滚后读取圆弧", expired);
            Expect<InteropException>(() => _ = arc.IsCurved, "回滚后读取类型", expired);
        }

        using var check = Transaction.Start("API 测试 · 回滚后重用轴号");
        Expect<ObjectDisposedException>(() => _ = line.Curve, "在新会话访问旧轴线");
        var fresh = Grid.Create(check.Document, ProbeLine());
        fresh.Name = name;
        CheckGrid(fresh, name, ProbeLine(), "回滚后重用");
        check.RollBack();
        log("优弧方向正确，回滚及释放后旧对象已失效，新会话可重用轴号。");
    }

    private static Line ProbeLine() => Line.CreateBound(Mm(0, 0), Mm(12000, 0));

    private static InteropException ExpectDuplicate(Grid grid, string name) =>
        Expect<InteropException>(() => grid.Name = name, $"重复轴号 {name}", "Grid name already in use");

    private static void CheckBlocked(Exception failure, Action next)
    {
        var blocked = Expect<InvalidOperationException>(next, "首次失败后继续操作");
        if (!ReferenceEquals(blocked.InnerException, failure))
            throw new InvalidOperationException("事务没有保留第一次写入失败。", blocked);
    }

    // InteropException 和 ObjectDisposedException 都继承 InvalidOperationException，须核对确切类型。
    private static T Expect<T>(Action operation, string label, string diagnostic = null) where T : Exception
    {
        try
        {
            operation();
        }
        catch (Exception ex) when (ex.GetType() == typeof(T) && ex is not InteropException { RollbackUnconfirmed: true })
        {
            // 参数异常核对形参，原生异常核对普通失败状态及具体原因，避免误把其他错误认作通过。
            if (ex is ArgumentException argument && argument.ParamName != diagnostic ||
                ex is InteropException native && (native.Status != 1 || !native.Message.Contains(diagnostic)))
                throw new InvalidOperationException($"{label} 失败原因与预期的 {diagnostic} 不符。", ex);
            return (T)ex;
        }
        throw new InvalidOperationException($"{label} 未抛出预期的 {typeof(T).Name}。");
    }
}
