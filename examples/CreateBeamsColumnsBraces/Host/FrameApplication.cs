using System;
using System.Drawing;
using BIMBaseCS.ApplicationService;
using BIMBaseCS.Attributes;
using BIMBaseCS.Events;
using BIMBaseCS.UI;

namespace BIMBase.Revit.Examples
{
    [BPExternalAplicationAttribute]
    public sealed class FrameApplication : IExternalApplication
    {
        private const string Category = "快速框架模型 · BIMBase";
        private const string Panel = "框架生成";
        internal const string BracedCommand = "BRCreateBeamsColumnsBraces";
        internal const string BracedShortcut = "CBCB";
        internal const string BeamColumnCommand = "BRCreateBeamsColumns";
        internal const string BraceCommand = "BRManageFrameBraces";

        private BPUIApplication ui;
        private Icon bracedIcon, beamColumnIcon, braceIcon;
        private bool installing, ownsCategory;

        public override void onStartup(BPUIApplication application)
        {
            ui = application;
            bracedIcon = ReadIcon("frame-braced.ico");
            beamColumnIcon = ReadIcon("frame-beam-column.ico");
            braceIcon = ReadIcon("brace-edit.ico");
            BPApplication.singleton().MenuSwitch += MenuChanged;
            EnsureRibbon();
        }

        public override void onShutdown(BPUIApplication application)
        {
            BPApplication.singleton().MenuSwitch -= MenuChanged;
            if (ownsCategory)
                application.uiManager?.uiRibbonPanel?.ribbonRemoveCategory(Category);
            bracedIcon?.Dispose();
            beamColumnIcon?.Dispose();
            braceIcon?.Dispose();
            ownsCategory = false;
            ui = null;
        }

        private static Icon ReadIcon(string name)
        {
            using var stream = typeof(FrameApplication).Assembly.GetManifestResourceStream(name);
            if (stream == null)
                return null;
            using var icon = new Icon(stream, 32, 32);
            return (Icon)icon.Clone();
        }

        private void MenuChanged(object sender, BPMenuSwitchEventArgs arguments) => EnsureRibbon();

        private void EnsureRibbon()
        {
            if (installing)
                return;
            var ribbon = ui?.uiManager?.uiRibbonPanel;
            if (ribbon == null || ribbon.ribbonIsExistCategory(Category))
                return;

            installing = true;
            try
            {
                var small = new tagsize { cx = 16, cy = 16 };
                var large = new tagsize { cx = 32, cy = 32 };
                if (!ribbon.ribbonAddCategory(Category, 0, 0, small, large, -1))
                    return;
                ownsCategory = true;
                if (!ribbon.ribbonAddPanel(Category, Panel, IntPtr.Zero, 1, -1) ||
                    !ribbon.ribbonAddButton(Category, Panel, "生成梁柱支撑框架", BracedShortcut, bracedIcon?.Handle ?? IntPtr.Zero) ||
                    !ribbon.ribbonAddButton(Category, Panel, "生成梁柱框架", BeamColumnCommand, beamColumnIcon?.Handle ?? IntPtr.Zero) ||
                    !ribbon.ribbonAddButton(Category, Panel, "批量管理支撑", BraceCommand, braceIcon?.Handle ?? IntPtr.Zero))
                {
                    ribbon.ribbonRemoveCategory(Category);
                    ownsCategory = false;
                    return;
                }
                ribbon.ribbonRecalcLayout();
            }
            finally
            {
                installing = false;
            }
        }
    }
}
