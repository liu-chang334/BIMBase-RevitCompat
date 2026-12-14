using System;
using System.Diagnostics;
using System.Windows.Forms;
using BIMBaseCS.ApplicationService;
using BIMBaseCS.Attributes;
using BIMBaseCS.UI;

namespace BIMBase.Revit.Examples
{
    // 两个命令名分别注册，让功能区和命令栏都能按完整名称直接查找。
    [BPExternalCommandAttribute(name = FrameApplication.BracedCommand)]
    public sealed class CreateFrameCommand : IBPFunctionCommand
    {
        public override void onExcute(BPCommandContext context) => CommandRunner.Execute(CreateBeamsColumnsBraces.Run);
    }

    [BPExternalCommandAttribute(name = FrameApplication.BracedShortcut)]
    public sealed class CreateFrameShortcutCommand : IBPFunctionCommand
    {
        public override void onExcute(BPCommandContext context) => CommandRunner.Execute(CreateBeamsColumnsBraces.Run);
    }

    [BPExternalCommandAttribute(name = FrameApplication.BeamColumnCommand)]
    public sealed class CreateBeamColumnCommand : IBPFunctionCommand
    {
        public override void onExcute(BPCommandContext context) => CommandRunner.Execute(CreateBeamsColumnsBraces.RunWithoutBraces);
    }

    [BPExternalCommandAttribute(name = FrameApplication.BraceCommand)]
    public sealed class ManageBracesCommand : IBPFunctionCommand
    {
        public override void onExcute(BPCommandContext context) => CommandRunner.Execute(CreateBeamsColumnsBraces.ManageBraces);
    }

    internal static class CommandRunner
    {
        private sealed class HostWindow : IWin32Window
        {
            public IntPtr Handle { get; }
            public HostWindow(IntPtr handle) { Handle = handle; }
        }

        private static bool running;

        internal static void Execute(Action<IWin32Window> run)
        {
            if (running)
                return;
            running = true;
            try
            {
                using var process = Process.GetCurrentProcess();
                var owner = new HostWindow(process.MainWindowHandle);
                if (BPApplication.singleton().activeDocument == null)
                {
                    MessageBox.Show(owner, "请先打开可编辑的 BIMBase 工程。");
                    return;
                }
                run(owner);
            }
            catch (Exception ex)
            {
                MessageBox.Show(ex.Message, "快速框架模型", MessageBoxButtons.OK, MessageBoxIcon.Error);
            }
            finally
            {
                running = false;
            }
        }
    }
}
