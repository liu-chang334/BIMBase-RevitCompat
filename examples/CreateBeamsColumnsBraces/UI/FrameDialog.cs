using System;
using System.Collections.Generic;
using System.Drawing;
using System.Linq;
using System.Windows.Forms;

using BIMBase.Structure.DB;
using BIMBase.Structure.DB.Structure;
using static BIMBase.Revit.Examples.CreateBeamsColumnsBraces;

namespace BIMBase.Revit.Examples
{
    internal sealed class FrameDialog : Form
    {
        internal static readonly string[] Materials =
            { "随布置楼层材料", "混凝土 C30", "混凝土 C40", "混凝土 C50", "钢材 Q235", "钢材 Q355" };
        private readonly FrameOptions options;
        private readonly int previousCount;
        private readonly NumericUpDown columnsX = Number(1, 20, 2);
        private readonly NumericUpDown columnsY = Number(1, 20, 2);
        private readonly NumericUpDown spacing = Number(1524.01m, 9144000, 6096, 2);
        private readonly NumericUpDown floors;
        private readonly ComboBox columnSection, beamSection, braceSection;
        private readonly ComboBox columnMaterial = Choices(Materials);
        private readonly ComboBox beamMaterial = Choices(Materials);
        private readonly ComboBox braceMaterial = Choices(Materials);
        private readonly Label summary = new Label { AutoSize = true, Margin = new Padding(0, 11, 0, 0) };
        private readonly Panel preview = new Panel { Dock = DockStyle.Fill, BackColor = Color.White };
        private readonly Button submit;

        public FramePlan Plan { get; private set; }
        public FrameDialog(FrameOptions options, int previousCount)
        {
            this.options = options;
            this.previousCount = previousCount;
            bool includeBraces = options.IncludeBraces;
            columnsX.Value = options.XCount;
            columnsY.Value = options.YCount;
            spacing.Value = (decimal)(options.SpacingFeet * MmPerFoot);
            floors = Number(1, options.MaxFloors, options.Floors);
            columnSection = SectionChoices(options.ColumnTypes, options.Column);
            beamSection = SectionChoices(options.FramingTypes, options.Beam);
            if (includeBraces)
                braceSection = SectionChoices(options.FramingTypes, options.Brace);

            Text = includeBraces ? "生成梁柱支撑框架" : "生成梁柱框架";
            Font = SystemFonts.MessageBoxFont;
            AutoScaleMode = AutoScaleMode.Dpi;
            ClientSize = new Size(755, includeBraces ? 374 : 342);
            StartPosition = FormStartPosition.CenterParent;
            FormBorderStyle = FormBorderStyle.FixedDialog;
            MaximizeBox = MinimizeBox = ShowInTaskbar = false;

            var page = new TableLayoutPanel { Dock = DockStyle.Fill, Padding = new Padding(14), ColumnCount = 2, RowCount = 2 };
            page.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 64));
            page.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 36));
            page.RowStyles.Add(new RowStyle(SizeType.Percent, 100));
            page.RowStyles.Add(new RowStyle(SizeType.Absolute, 43));
            Controls.Add(page);

            var fields = new TableLayoutPanel { Dock = DockStyle.Fill, ColumnCount = 3, AutoSize = true };
            fields.ColumnStyles.Add(new ColumnStyle(SizeType.Absolute, 105));
            fields.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 55));
            fields.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 45));
            AddRow(fields, "X 向柱数", columnsX);
            AddRow(fields, "Y 向柱数", columnsY);
            AddRow(fields, "等轴距 (mm)", spacing);
            AddRow(fields, "层数", floors, Caption($"最多可生成 {options.MaxFloors} 层"));
            AddRow(fields, "", Caption("截面规格"), Caption("材料等级"));
            AddRow(fields, "柱", columnSection, columnMaterial);
            AddRow(fields, "梁", beamSection, beamMaterial);
            if (includeBraces)
                AddRow(fields, "支撑", braceSection, braceMaterial);
            page.Controls.Add(fields, 0, 0);
            var previewBox = new GroupBox { Text = "框架布置示意", Dock = DockStyle.Fill, Padding = new Padding(8) };
            previewBox.Controls.Add(preview);
            page.Controls.Add(previewBox, 1, 0);

            var footer = new FlowLayoutPanel { Dock = DockStyle.Fill, FlowDirection = FlowDirection.RightToLeft };
            var cancel = new Button { Text = "取消", DialogResult = DialogResult.Cancel, AutoSize = true };
            submit = new Button { Text = previousCount == 0 ? "生成框架" : "重建框架", AutoSize = true };
            footer.Controls.Add(cancel);
            footer.Controls.Add(submit);
            page.Controls.Add(footer, 1, 1);
            page.Controls.Add(summary, 0, 1);
            AcceptButton = submit;
            CancelButton = cancel;

            foreach (var input in new[] { columnsX, columnsY, spacing, floors })
                input.ValueChanged += (_, __) => RefreshPlan();
            foreach (var input in new[] { columnSection, beamSection, braceSection, columnMaterial, beamMaterial, braceMaterial })
                if (input != null)
                    input.SelectedIndexChanged += (_, __) => RefreshPlan();
            preview.Paint += (_, e) => DrawPreview(e.Graphics);
            submit.Click += (_, __) => AcceptPlan();
            RefreshPlan();
        }

        private static NumericUpDown Number(decimal min, decimal max, decimal initial, int decimals = 0) =>
            new NumericUpDown { Minimum = min, Maximum = max, Value = initial, DecimalPlaces = decimals, Dock = DockStyle.Fill };

        private static ComboBox Choices<T>(IEnumerable<T> choices)
        {
            var input = new ComboBox { DropDownStyle = ComboBoxStyle.DropDownList, Dock = DockStyle.Fill, DropDownWidth = 210 };
            foreach (var choice in choices)
                input.Items.Add(choice);
            input.SelectedIndex = 0;
            return input;
        }

        private static ComboBox SectionChoices(IReadOnlyList<FamilySymbol> sections, FamilySymbol selected)
        {
            var box = Choices(sections);
            box.DropDownWidth = 330;
            box.FormattingEnabled = true;
            box.Format += (_, e) =>
            {
                if (e.ListItem is FamilySymbol type)
                    e.Value = type.IsPending ? "矩形 " + type.Name : type.FamilyName + " · " + type.Name;
            };
            box.SelectedItem = selected;
            return box;
        }

        private static Label Caption(string text) =>
            new Label { Text = text, TextAlign = ContentAlignment.MiddleLeft, Dock = DockStyle.Fill };

        private static void AddRow(TableLayoutPanel panel, string name, Control first, Control second = null)
        {
            int row = panel.RowCount++;
            panel.RowStyles.Add(new RowStyle(SizeType.Absolute, 33));
            panel.Controls.Add(Caption(name), 0, row);
            panel.Controls.Add(first, 1, row);
            if (second == null)
                panel.SetColumnSpan(first, 2);
            else
                panel.Controls.Add(second, 2, row);
        }

        private void RefreshPlan()
        {
            try
            {
                options.XCount = (int)columnsX.Value;
                options.YCount = (int)columnsY.Value;
                options.Floors = (int)floors.Value;
                options.SpacingFeet = (double)spacing.Value / MmPerFoot;
                options.Column = (FamilySymbol)columnSection.SelectedItem;
                options.Beam = (FamilySymbol)beamSection.SelectedItem;
                options.ColumnMaterial = (StructuralMaterial)columnMaterial.SelectedIndex;
                options.BeamMaterial = (StructuralMaterial)beamMaterial.SelectedIndex;
                if (options.IncludeBraces)
                {
                    options.Brace = (FamilySymbol)braceSection.SelectedItem;
                    options.BraceMaterial = (StructuralMaterial)braceMaterial.SelectedIndex;
                }
                Plan = new FramePlan(options);
                summary.Text = $"预计生成 {floors.Value} 层，{Plan.Counts}";
            }
            catch (ArgumentException error)
            {
                Plan = null;
                summary.Text = error.Message;
            }
            submit.Enabled = Plan != null;
            summary.ForeColor = submit.Enabled ? SystemColors.ControlText : Color.Firebrick;
            preview.Invalidate();
        }

        private void AcceptPlan()
        {
            RefreshPlan();
            if (Plan == null)
                return;
            if (previousCount > 0 && MessageBox.Show(this,
                $"将替换工程内 {previousCount} 根有框架标记的构件，包括其他版本示例标记的构件。\n新框架：{Plan.Counts}。\n\n确定重建框架吗？",
                "确认重建框架", MessageBoxButtons.YesNo, MessageBoxIcon.Question, MessageBoxDefaultButton.Button2)
                != DialogResult.Yes)
                return;

            DialogResult = DialogResult.OK;
            Close();
        }

        private void DrawPreview(Graphics graphics)
        {
            if (Plan == null)
                return;
            var members = Plan.Members;
            double baseHeight = options.Storeys[0].Base.Elevation;
            PointF Project(Point3 point) => new PointF((float)(point.X * .78 - point.Y * .58),
                (float)((point.X + point.Y) * .31 - (point.Z - baseHeight) * .92));
            var points = members.SelectMany(member => new[] { Project(member.Start), Project(member.End) }).ToArray();
            float left = points.Min(p => p.X), top = points.Min(p => p.Y);
            float width = points.Max(p => p.X) - left, height = points.Max(p => p.Y) - top;
            float scale = Math.Min((preview.Width - 20) / Math.Max(1, width), (preview.Height - 20) / Math.Max(1, height));
            if (scale <= 0)
                return;
            PointF Map(Point3 point)
            {
                var p = Project(point);
                return new PointF((p.X - left) * scale + (preview.Width - width * scale) / 2,
                                  (p.Y - top) * scale + (preview.Height - height * scale) / 2);
            }
            graphics.SmoothingMode = System.Drawing.Drawing2D.SmoothingMode.AntiAlias;
            using var columnPen = new Pen(Color.SlateGray, 2);
            using var beamPen = new Pen(Color.SteelBlue, 2);
            using var bracePen = new Pen(Color.LightSeaGreen, 1.8f);
            foreach (var member in members)
                graphics.DrawLine(member.Kind == StructuralKind.Column ? columnPen :
                    member.Kind == StructuralKind.Beam ? beamPen : bracePen, Map(member.Start), Map(member.End));
        }
    }
}
