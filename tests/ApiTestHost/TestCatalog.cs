using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Runtime.CompilerServices;
using System.Security.Cryptography;

namespace BIMBase.Revit.ApiTestHost;

internal sealed class TestCase
{
    internal string Id { get; }
    internal string Title { get; }
    internal Action<Action<string>> Execute { get; }

    internal TestCase(string id, string title, Action<Action<string>> execute) =>
        (Id, Title, Execute) = (id, title, execute);
}

/// <summary>从固定路径读取用例。仅缓存最后一次完整发现成功的版本，读取失败时不回退执行。</summary>
internal sealed class TestCatalog
{
    private const string AttributeName = "BIMBase.Revit.ApiTests.ApiTestAttribute";
    private string digest;
    private TestCase[] cases;

    internal string DllPath { get; }
    internal string Version => digest?.Substring(0, 12);

    internal TestCatalog(string dllPath) => DllPath = Path.GetFullPath(dllPath);

    internal IReadOnlyList<TestCase> Load()
    {
        if (!File.Exists(DllPath))
            throw new FileNotFoundException("找不到测试 DLL，请运行 scripts\\Build-ApiTests.ps1。", DllPath);
        byte[] image = File.ReadAllBytes(DllPath);
        using var sha = SHA256.Create();
        string hash = BitConverter.ToString(sha.ComputeHash(image)).Replace("-", "");
        if (hash == digest)
            return cases;

        // net48 无法单独卸载程序集。按内容复用，且不让宿主锁定待发布的 DLL。
        TestCase[] discovered = Discover(Assembly.Load(image));
        cases = discovered;
        digest = hash;
        return cases;
    }

    internal TestCase Resolve(string id) =>
        Load().FirstOrDefault(c => string.Equals(c.Id, id, StringComparison.OrdinalIgnoreCase))
        ?? throw new InvalidOperationException($"新版测试 DLL 中没有用例 {id}。请用 BRT 重新选择。");

    private static TestCase[] Discover(Assembly assembly)
    {
        var found = new Dictionary<string, TestCase>(StringComparer.OrdinalIgnoreCase);
        const BindingFlags flags = BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.Static |
                                   BindingFlags.Instance | BindingFlags.DeclaredOnly;
        foreach (var type in assembly.GetTypes())
        foreach (var method in type.GetMethods(flags))
        {
            // 只读取元数据。宿主不引用 ApiTests，也不在反射扫描时运行测试代码。
            var tag = method.CustomAttributes.SingleOrDefault(a => a.AttributeType.FullName == AttributeName);
            if (tag == null)
                continue;

            var args = tag.ConstructorArguments;
            string location = type.FullName + "." + method.Name;
            if (args.Count != 2 || !(args[0].Value is string id) || !(args[1].Value is string title) ||
                string.IsNullOrWhiteSpace(id) || id != id.Trim() || string.IsNullOrWhiteSpace(title))
                throw new InvalidOperationException($"{location} 的 ApiTest 需要非空的 ID 和标题。");
            if (found.ContainsKey(id))
                throw new InvalidOperationException($"用例 ID 重复：{id}（忽略大小写）。");

            var parameters = method.GetParameters();
            if (!type.IsVisible || !method.IsPublic || !method.IsStatic || method.ContainsGenericParameters ||
                method.ReturnType != typeof(void) || method.IsDefined(typeof(AsyncStateMachineAttribute), false) ||
                parameters.Length > 1 || (parameters.Length == 1 && parameters[0].ParameterType != typeof(Action<string>)))
                throw new InvalidOperationException($"{location} 必须是公开类型上的同步 public static void 方法，" +
                    "参数为空或仅有一个 Action<string> 日志回调。");

            // 直接调用委托，保留用例异常的真实类型及调用栈。
            Action<Action<string>> run;
            if (parameters.Length == 0)
            {
                var action = (Action)method.CreateDelegate(typeof(Action));
                run = _ => action();
            }
            else
            {
                run = (Action<Action<string>>)method.CreateDelegate(typeof(Action<Action<string>>));
            }
            found.Add(id, new TestCase(id, title, run));
        }
        if (found.Count == 0)
            throw new InvalidOperationException("测试 DLL 中未发现 [ApiTest] 方法。");
        return found.Values.OrderBy(c => c.Id, StringComparer.OrdinalIgnoreCase).ToArray();
    }
}
