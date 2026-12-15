using System;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Text;

namespace BIMBase.Revit.ApiTestHost;

/// <summary>仅从 BIMBase 命令线程同步运行。跨编译只记忆用例 ID，不保存委托和工程引用。</summary>
internal sealed class TestRunner
{
    private readonly Func<string> projectPath;

    internal TestCatalog Catalog { get; }
    internal string LastId { get; private set; }
    internal string LastProject { get; private set; }
    internal string LogDirectory { get; }

    internal TestRunner(string dllPath, string logDirectory, Func<string> projectPath)
    {
        Catalog = new TestCatalog(dllPath);
        LogDirectory = logDirectory;
        this.projectPath = projectPath;
    }

    internal TestResult Run(string id)
    {
        var result = new TestResult(LogDirectory);
        var timer = Stopwatch.StartNew();
        try
        {
            result.Write($"运行 {id}  ·  {Catalog.DllPath}");
            string project = projectPath();
            if (project == null)
                throw new InvalidOperationException("请先打开可编辑的 BIMBase 测试工程。");

            result.Write($"工程  ·  {project}");
            var test = Catalog.Resolve(id);
            result.Write($"{test.Title}  ·  SHA-256 {Catalog.Version}");
            LastId = test.Id;
            LastProject = project;
            test.Execute(result.Write);
            result.Write($"[PASS] {id}  ·  {timer.ElapsedMilliseconds} ms");
        }
        catch (Exception error)
        {
            result.Fail(error, $"{id}  ·  {timer.ElapsedMilliseconds} ms");
        }
        result.Save();
        return result;
    }
}

/// <summary>每次执行独立记录。日志写盘失败不改变已提交的建模结果。</summary>
internal sealed class TestResult
{
    private readonly StringBuilder output = new();
    internal string LogPath { get; }
    internal string Text => output.ToString();
    internal string Error { get; private set; }

    internal TestResult(string folder) =>
        LogPath = Path.Combine(folder, DateTime.Now.ToString("yyyy-MM-dd") + ".log");

    internal void Write(string message) => output.AppendLine($"[{DateTime.Now:HH:mm:ss.fff}] {message}");

    internal void Fail(Exception error, string operation)
    {
        Error = error.Message;
        Write($"[FAIL] {operation}");
        output.AppendLine(error.ToString());
        if (error is ReflectionTypeLoadException load)
            foreach (var cause in load.LoaderExceptions.Where(e => e != null))
                output.AppendLine(cause.ToString());
    }

    internal void Save()
    {
        try
        {
            Directory.CreateDirectory(Path.GetDirectoryName(LogPath));
            File.AppendAllText(LogPath, Text + Environment.NewLine, Encoding.UTF8);
        }
        catch (Exception ex)
        {
            Write($"[WARN] 日志未写入 {LogPath}。{ex.Message}");
        }
    }
}
