# 独立的梁柱斜撑测试插件，构建目标与同名 csproj 对应。
bimbase_add_example(CreateBeamsColumnsBraces
    Host/FrameApplication.cs
    Host/Commands.cs
    Model/FrameOptions.cs
    Model/FramePlan.cs
    CreateBeamsColumnsBraces.cs
    UI/FrameDialog.cs
    UI/BraceDialog.cs
    Resources/frame-braced.ico
    Resources/frame-beam-column.ico
    Resources/brace-edit.ico)
