using System;
using System.Collections.Generic;
using System.Drawing;
using System.Linq;
using System.Windows.Forms;

namespace BIMBase.Revit.ApiTestHost;

/// <summary>模态管理器。扫描与执行由当前命令线程串行处理，测试结束前不退出命令。</summary>
internal sealed class TestDialog : Form
{
    private readonly TestRunner runner;
    private readonly TextBox search = new() { Dock = DockStyle.Fill };
    private readonly ListView list = new()
    {
        View = View.Details, Dock = DockStyle.Fill, FullRowSelect = true, MultiSelect = false,
        HideSelection = false, HeaderStyle = ColumnHeaderStyle.Nonclickable
    };
    private readonly TextBox output = new()
    {
        ReadOnly = true, Multiline = true, ScrollBars = ScrollBars.Vertical, Dock = DockStyle.Fill,
        BackColor = Color.FromArgb(246, 248, 251), ForeColor = Color.FromArgb(30, 46, 68)
    };
    private readonly Label status = new() { AutoEllipsis = true, Dock = DockStyle.Fill, TextAlign = ContentAlignment.MiddleLeft };
    private readonly Button run = new() { Text = "运行选中用例", Dock = DockStyle.Fill, Enabled = false };
    private readonly Button refresh = new() { Text = "刷新 DLL", Dock = DockStyle.Fill };
    private IReadOnlyList<TestCase> tests = Array.Empty<TestCase>();
    private bool executing;
    private string SelectedId => list.SelectedItems.Count == 1 ? list.SelectedItems[0].Text : null;

    internal TestDialog(TestRunner runner, string project)
    {
        this.runner = runner;
        Text = TestCommands.Caption + "  ·  BRT";
        StartPosition = FormStartPosition.CenterParent;
        Font = new Font("Microsoft YaHei UI", 9.5f);
        AutoScaleMode = AutoScaleMode.Dpi;
        AutoScaleDimensions = new SizeF(96, 96);
        ClientSize = new Size(770, 550);
        MinimumSize = new Size(600, 460);
        BackColor = Color.White;
        ShowInTaskbar = false;
        MinimizeBox = false;

        var layout = new TableLayoutPanel { Dock = DockStyle.Fill, Padding = new Padding(14), ColumnCount = 3, RowCount = 7 };
        layout.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 100));
        layout.ColumnStyles.Add(new ColumnStyle(SizeType.Absolute, 116));
        layout.ColumnStyles.Add(new ColumnStyle(SizeType.Absolute, 124));
        foreach (var h in new[] { 29, 40, -43, 30, -57, 28, 42 })
            layout.RowStyles.Add(h < 0 ? new RowStyle(SizeType.Percent, -h) : new RowStyle(SizeType.Absolute, h));

        void Row(Control control, int index)
        {
            layout.Controls.Add(control, 0, index);
            layout.SetColumnSpan(control, 3);
        }

        Label Caption(string text) => new()
        {
            Text = text, AutoEllipsis = true, Dock = DockStyle.Fill, TextAlign = ContentAlignment.MiddleLeft
        };

        Row(Caption("当前工程    " + (project ?? "请先打开可编辑的工程副本")), 0);
        layout.Controls.Add(search, 0, 1);
        layout.Controls.Add(refresh, 1, 1);
        var clear = new Button { Text = "清空筛选", Dock = DockStyle.Fill };
        layout.Controls.Add(clear, 2, 1);
        list.Columns.Add("用例 ID", 260);
        list.Columns.Add("测试内容", 440);
        list.Resize += (_, _) =>
        {
            list.Columns[0].Width = (int)(list.ClientSize.Width * 0.41);
            list.Columns[1].Width = Math.Max(80, list.ClientSize.Width - list.Columns[0].Width - 5);
        };
        Row(list, 2);
        Row(status, 3);
        Row(output, 4);
        Row(Caption("日志    " + runner.LogDirectory), 5);
        var warning = Caption("写入测试会修改当前工程，请使用工程副本。");
        warning.ForeColor = Color.FromArgb(145, 77, 10);
        layout.Controls.Add(warning, 0, 6);
        var close = new Button { Text = "关闭", Dock = DockStyle.Fill, DialogResult = DialogResult.Cancel };
        layout.Controls.Add(close, 1, 6);
        layout.Controls.Add(run, 2, 6);
        run.BackColor = Color.FromArgb(25, 92, 175);
        run.ForeColor = Color.White;
        run.FlatStyle = FlatStyle.Flat;
        Controls.Add(layout);
        CancelButton = close;

        Shown += (_, _) => Reload();
        refresh.Click += (_, _) => Reload();
        search.TextChanged += (_, _) => Filter();
        clear.Click += (_, _) => search.Clear();
        list.SelectedIndexChanged += (_, _) => run.Enabled = !executing && SelectedId != null;
        run.Click += (_, _) => RunSelected();
        FormClosing += (_, args) => args.Cancel = executing;
    }

    private void Reload()
    {
        try
        {
            tests = runner.Catalog.Load();
            Filter();
            output.Text = "输入 ID 或标题筛选用例。修改代码后运行 Build-ApiTests.ps1，再用 BRR 重跑。"
                + Environment.NewLine + runner.Catalog.DllPath;
        }
        catch (Exception ex)
        {
            tests = Array.Empty<TestCase>();
            list.Items.Clear();
            run.Enabled = false;
            var result = new TestResult(runner.LogDirectory);
            result.Fail(ex, "加载测试 DLL");
            result.Save();
            ShowResult(result);
        }
    }

    private void Filter()
    {
        string preferred = SelectedId ?? runner.LastId;
        string text = search.Text.Trim();
        list.BeginUpdate();
        try
        {
            list.Items.Clear();
            ListViewItem target = null;
            foreach (var test in tests)
            {
                if ((test.Id + " " + test.Title).IndexOf(text, StringComparison.OrdinalIgnoreCase) < 0)
                    continue;
                var item = list.Items.Add(test.Id);
                item.SubItems.Add(test.Title);
                if (string.Equals(test.Id, preferred, StringComparison.OrdinalIgnoreCase))
                    target = item;
            }
            if (list.Items.Count > 0)
            {
                target ??= list.Items[0];
                target.Selected = true;
                target.EnsureVisible();
            }
        }
        finally { list.EndUpdate(); }

        run.Enabled = SelectedId != null;
        status.ForeColor = Color.DimGray;
        status.Text = $"匹配 {list.Items.Count} / {tests.Count} 个用例    ·    DLL {runner.Catalog.Version}";
    }

    private void RunSelected()
    {
        string id = SelectedId;
        if (executing || id == null)
            return;
        executing = true;
        run.Enabled = refresh.Enabled = false;
        UseWaitCursor = true;
        try
        {
            status.Text = "运行中    " + id;
            status.Refresh();
            ShowResult(runner.Run(id));
        }
        finally
        {
            UseWaitCursor = executing = false;
            run.Enabled = refresh.Enabled = true;
        }
    }

    private void ShowResult(TestResult result)
    {
        status.Text = result.Error == null ? "通过    " + runner.LastId : "失败    " + result.Error;
        status.ForeColor = result.Error == null ? Color.DarkGreen : Color.Firebrick;
        output.Text = result.Text;
    }
}
