using System;
using System.Diagnostics;
using System.IO;
using System.Windows.Forms;
using System.Xml;
using BIMBaseCS.ApplicationService;
using BIMBaseCS.Attributes;
using BIMBaseCS.UI;

namespace BIMBase.Revit.ApiTestHost;

/// <summary>打开测试管理器并重新扫描最新用例。</summary>
[BPExternalCommandAttribute(name = TestCommands.Manage)]
public sealed class ManageTests : IBPFunctionCommand
{
    public override void onExcute(BPCommandContext context) => TestCommands.Open(false);
}

/// <summary>在同一工程中，按 ID 执行上次所选用例的最新版本。</summary>
[BPExternalCommandAttribute(name = TestCommands.Repeat)]
public sealed class RepeatTest : IBPFunctionCommand
{
    public override void onExcute(BPCommandContext context) => TestCommands.Open(true);
}

internal static class TestCommands
{
    internal const string Manage = "BRT";
    internal const string Repeat = "BRR";
    internal const string Caption = "BIMBase API 测试";
    private static readonly string LogDirectory = Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "BIMBase-RevitCompat", "ApiTests");
    private static TestRunner runner;
    private static bool running;

    private sealed class HostWindow : IWin32Window
    {
        public IntPtr Handle { get; }
        internal HostWindow(IntPtr handle) => Handle = handle;
    }

    private static string CurrentProject() => BPApplication.singleton().activeDocument?.getProjectFullPath();

    private static string LocateCases()
    {
        string host = typeof(TestCommands).Assembly.Location;
        if (string.IsNullOrEmpty(host))
        {
            // 宿主若从字节加载入口，按注册时写入的绝对路径定位，禁止从当前工程目录搜索 DLL。
            var xml = new XmlDocument { XmlResolver = null };
            xml.Load(Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.CommonApplicationData),
                @"PKPM\BIMBase\Plugins\Pro\V1.6\c#plugin\ApiTestHost.plugin"));
            host = xml.SelectSingleNode("/BIMBasePlugins/Plugin/EntryAssembly")?.InnerText;
        }
        if (string.IsNullOrWhiteSpace(host) || !Path.IsPathRooted(host))
            throw new InvalidOperationException("无法确定 ApiTestHost 的入口路径，请检查 .plugin 配置。");
        return Path.Combine(Path.GetDirectoryName(host), "ApiTests.dll");
    }

    internal static void Open(bool repeat)
    {
        if (running)
            return;
        running = true;
        try
        {
            using var process = Process.GetCurrentProcess();
            var owner = new HostWindow(process.MainWindowHandle);
            runner ??= new TestRunner(LocateCases(), LogDirectory, CurrentProject);
            string current = CurrentProject();
            // 首次执行或切换工程后，要求在管理器中明确选择，防止直接改写另一个工程。
            if (repeat && runner.LastId != null && !string.IsNullOrEmpty(current) &&
                string.Equals(runner.LastProject, current, StringComparison.OrdinalIgnoreCase))
            {
                var result = runner.Run(runner.LastId);
                string message = result.Error == null ? result.Text : "[FAIL] " + result.Error;
                MessageBox.Show(owner, message + "\r\n日志  " + result.LogPath, Caption + " · " + runner.LastId,
                    MessageBoxButtons.OK, result.Error == null ? MessageBoxIcon.Information : MessageBoxIcon.Error);
                return;
            }

            using var dialog = new TestDialog(runner, current);
            dialog.ShowDialog(owner);
        }
        catch (Exception ex)
        {
            var result = new TestResult(LogDirectory);
            result.Fail(ex, repeat ? Repeat : Manage);
            result.Save();
            MessageBox.Show(result.Text + "\r\n日志  " + result.LogPath, Caption, MessageBoxButtons.OK, MessageBoxIcon.Error);
        }
        finally
        {
            running = false;
        }
    }
}
