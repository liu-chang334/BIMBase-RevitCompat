using System;
using System.Collections.Generic;
using System.Linq;
using System.Windows.Forms;
using BIMBase.Structure.DB;
using BIMBase.Structure.DB.Structure;
using BIMBase.Structure.Exceptions;

namespace BIMBase.Revit.Examples;

public static partial class CreateBeamsColumnsBraces
{
    private const string Title = "快速框架模型";

    public static void Run(IWin32Window owner = null) => RunFrame(owner, true);
    public static void RunWithoutBraces(IWin32Window owner = null) => RunFrame(owner, false);

    private static void RunFrame(IWin32Window owner, bool includeBraces) => ShowResult(owner, () =>
    {
        using var tx = Transaction.Start(includeBraces ? "生成梁柱支撑框架" : "生成梁柱框架");
        var doc = tx.Document;
        var options = new FrameOptions(doc, preferRectangles: true) { IncludeBraces = includeBraces };
        int previous = doc.GetGeneratedFrameCount();
        using var dialog = new FrameDialog(options, previous);
        if (dialog.ShowDialog(owner) != DialogResult.OK)
            return null;

        // 首次生成也启用标记，供下次命令识别。重建确认由窗体完成。
        doc.PrepareFrameReplacement(previous);
        CommitFrame(tx, options, dialog.Plan);
        return (previous == 0 ? "已生成" : "已重建") + $"框架，{dialog.Plan.Counts}。";
    });

    public static void ManageBraces(IWin32Window owner = null) => ShowResult(owner, () =>
    {
        using var tx = Transaction.Start("批量管理支撑");
        using var dialog = new BraceDialog(tx.Document);
        if (dialog.ShowDialog(owner) != DialogResult.OK)
            return null;
        tx.Document.StageBraces(dialog.Result);
        tx.Commit();
        return $"已{dialog.Verb} {dialog.Result.Count} 根支撑。";
    });

    private static void ShowResult(IWin32Window owner, Func<string> command)
    {
        try
        {
            string result = command();
            if (result != null)
                MessageBox.Show(owner, result, Title, MessageBoxButtons.OK, MessageBoxIcon.Information);
        }
        catch (InteropException ex) when (ex.RollbackUnconfirmed)
        {
            MessageBox.Show(owner, "无法确认回滚结果，请先检查模型，避免重复操作。\n" + ex.Message,
                Title, MessageBoxButtons.OK, MessageBoxIcon.Warning);
        }
        catch (Exception ex)
        {
            string hint = ex is DllNotFoundException || ex is EntryPointNotFoundException || ex.Message.Contains("ABI")
                ? "请确认已同步部署同一版本的 Native、Interop 和插件 DLL，并在结构专业运行。\n" : "";
            MessageBox.Show(owner, hint + ex.Message, Title, MessageBoxButtons.OK, MessageBoxIcon.Error);
        }
    }

    /// <summary>按默认参数追加一层框架。无界面调用不会替换已有框架。</summary>
    public static BusinessKey[] CreateDefaultFrame() => CreateFrame(options => true);

    /// <summary>按回调配置追加框架。取消时返回空数组，成功时按原示例顺序返回业务键。</summary>
    public static BusinessKey[] CreateFrame(Func<FrameOptions, bool> configure)
    {
        if (configure == null)
            throw new ArgumentNullException(nameof(configure));
        using var tx = Transaction.Start("CreateBeamsColumnsBraces");
        var options = new FrameOptions(tx.Document);
        if (!configure(options))
            return Array.Empty<BusinessKey>();
        return CommitFrame(tx, options, new FramePlan(options));
    }

    private static BusinessKey[] CommitFrame(Transaction tx, FrameOptions options, FramePlan plan)
    {
        var doc = tx.Document;
        var ids = new List<long>(plan.Members.Count);
        foreach (var member in plan.Members)
        {
            var storey = options.Storeys[member.Floor];
            long id;
            switch (member.Kind)
            {
                case StructuralKind.Column:
                    var point = new Point3(member.Start.X, member.Start.Y, 0);
                    id = doc.Create.NewColumn(point, options.Column.Id, storey.Top.Id);
                    doc.SetLevel(id, StructuralParameter.BaseLevel, storey.Base.Id);
                    doc.SetLevel(id, StructuralParameter.TopLevel, storey.Top.Id);
                    doc.SetOffset(id, StructuralParameter.TopOffset, 0);
                    doc.SetOffset(id, StructuralParameter.BaseOffset, 0);
                    doc.SetMaterial(id, options.ColumnMaterial);
                    break;
                case StructuralKind.Beam:
                    id = doc.Create.NewFamilyInstance(Line.CreateBound(member.Start, member.End),
                        options.Beam, storey.Top, StructuralType.Beam).Id;
                    doc.SetMaterial(id, options.BeamMaterial);
                    break;
                case StructuralKind.Brace:
                    id = doc.Create.NewFamilyInstance(Line.CreateBound(member.Start, member.End),
                        options.Brace, storey.Base, StructuralType.Brace).Id;
                    doc.SetLevel(id, StructuralParameter.ReferenceLevel, storey.Top.Id);
                    doc.SetMaterial(id, options.BraceMaterial);
                    break;
                default:
                    throw new InvalidOperationException("未知的框架构件类别。");
            }
            ids.Add(id);
        }

        tx.Commit();
        try
        {
            return ids.Select(doc.GetInstanceKey).ToArray();
        }
        catch (Exception ex)
        {
            throw new InvalidOperationException(
                $"已提交 {ids.Count} 个构件，但读取业务键失败。请先检查模型，避免重复生成。{ex.Message}", ex);
        }
    }
}
