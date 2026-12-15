using System;
using System.Collections.Generic;
using System.Linq;
using BIMBase.Structure.DB;
using BIMBase.Structure.DB.Structure;

namespace BIMBase.Revit.Examples;

public static partial class CreateBeamsColumnsBraces
{
    internal const double MmPerFoot = 304.8;

    // 保留原有 CreateFrame 回调的嵌套类型。所有类型 ID 只在本次事务内有效。
    public sealed class FrameOptions
    {
        public double SpacingFeet { get; set; } = 20;
        public int XCount { get; set; } = 2;
        public int YCount { get; set; } = 2;
        public int Floors { get; set; } = 1;
        public bool IncludeBraces { get; set; } = true;
        public int MaxFloors { get; }
        public IReadOnlyList<StoreyInfo> Storeys { get; }
        public IReadOnlyList<FamilySymbol> ColumnTypes { get; }
        public IReadOnlyList<FamilySymbol> FramingTypes { get; }
        public FamilySymbol Column { get; set; }
        public FamilySymbol Beam { get; set; }
        public FamilySymbol Brace { get; set; }
        public StructuralMaterial ColumnMaterial { get; set; }
        public StructuralMaterial BeamMaterial { get; set; }
        public StructuralMaterial BraceMaterial { get; set; }

        public int ColumnCount => XCount * YCount * Floors;
        public int BeamCount => ((XCount - 1) * YCount + XCount * (YCount - 1)) * Floors;
        public int BraceCount => IncludeBraces ? 2 * BeamCount : 0;

        internal FrameOptions(Document doc, bool preferRectangles = false)
        {
            Storeys = doc.Storeys;
            if (Storeys.Count == 0)
                throw new InvalidOperationException("请先在结构专业建立至少一个有层高的模型楼层。");
            int count = 1;
            while (count < Math.Min(10, Storeys.Count) && Storeys[count - 1].Top.Id == Storeys[count].Base.Id)
                ++count;
            MaxFloors = count;

            // 矩形只声明规格。未选中或取消时，不会在工程里留下新截面。
            var columns = doc.FamilySymbols.Where(s => s.Category == StructuralCategory.Columns).ToList();
            var framing = doc.FamilySymbols.Where(s => s.Category == StructuralCategory.Framing).ToList();
            var column = doc.Create.RectangularFamilySymbol(StructuralCategory.Columns, 400, 400);
            var beam = doc.Create.RectangularFamilySymbol(StructuralCategory.Framing, 300, 500);
            var brace = doc.Create.RectangularFamilySymbol(StructuralCategory.Framing, 200, 200);
            // 窗体沿用参考示例的矩形规格。无界面调用保留已有工程的默认截面及顺序。
            Column = preferRectangles || columns.Count == 0 ? column : columns[0];
            Beam = preferRectangles || framing.Count == 0 ? beam : framing[0];
            Brace = preferRectangles || framing.Count == 0 ? brace : framing[0];
            columns.Add(column);
            framing.Add(beam);
            framing.Add(brace);
            ColumnTypes = columns.AsReadOnly();
            FramingTypes = framing.AsReadOnly();
        }

        internal void Validate()
        {
            if (!(SpacingFeet > 5 && SpacingFeet <= 30000))
                throw new ArgumentException("轴距应大于 1524 mm 且不超过 9144000 mm。");
            if (XCount < 1 || XCount > 20 || YCount < 1 || YCount > 20)
                throw new ArgumentException("每个方向可设置 1 至 20 根柱。");
            if (Floors < 1 || Floors > MaxFloors)
                throw new ArgumentException($"从起始楼层最多可连续生成 {MaxFloors} 层。");
            if (!ColumnTypes.Contains(Column) || !FramingTypes.Contains(Beam) ||
                (IncludeBraces && !FramingTypes.Contains(Brace)))
                throw new ArgumentException("请从本次事务的截面列表中选择构件类型。");
            if (BeamCount > 0 && Storeys.Take(Floors).Any(s => !(Beam.Height > 0 && Beam.Height < s.Height)))
                throw new ArgumentException("梁截面高度必须小于所选楼层的层高。");
        }
    }
}
