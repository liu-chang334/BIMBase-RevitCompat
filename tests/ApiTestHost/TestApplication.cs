using System;
using BIMBaseCS.ApplicationService;
using BIMBaseCS.Attributes;
using BIMBaseCS.Events;
using BIMBaseCS.UI;

namespace BIMBase.Revit.ApiTestHost;

/// <summary>一次注册 BRT、BRR 的功能区入口，切换专业菜单时恢复按钮。</summary>
[BPExternalAplicationAttribute]
public sealed class TestApplication : IExternalApplication
{
    private const string Category = "Revit API 测试";
    private const string Panel = "兼容接口";
    private BPUIApplication application;
    private bool installing, ownsCategory;

    public override void onStartup(BPUIApplication app)
    {
        application = app;
        BPApplication.singleton().MenuSwitch += MenuChanged;
        EnsureRibbon();
    }

    public override void onShutdown(BPUIApplication app)
    {
        BPApplication.singleton().MenuSwitch -= MenuChanged;
        if (ownsCategory)
            app.uiManager?.uiRibbonPanel?.ribbonRemoveCategory(Category);
        ownsCategory = false;
        application = null;
    }

    private void MenuChanged(object sender, BPMenuSwitchEventArgs args) => EnsureRibbon();

    private void EnsureRibbon()
    {
        var ribbon = application?.uiManager?.uiRibbonPanel;
        if (installing || ribbon == null || ribbon.ribbonIsExistCategory(Category))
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
                !ribbon.ribbonAddButton(Category, Panel, "测试管理器", TestCommands.Manage, IntPtr.Zero) ||
                !ribbon.ribbonAddButton(Category, Panel, "重复上次测试", TestCommands.Repeat, IntPtr.Zero))
            {
                ribbon.ribbonRemoveCategory(Category);
                ownsCategory = false;
            }
            ribbon.ribbonRecalcLayout();
        }
        finally
        {
            installing = false;
        }
    }
}
