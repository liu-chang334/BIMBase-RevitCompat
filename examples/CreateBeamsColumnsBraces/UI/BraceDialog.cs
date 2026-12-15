using System;
using System.Drawing;
using System.Windows.Forms;

using BIMBase.Structure.DB;
using BIMBase.Structure.DB.Structure;
using static BIMBase.Revit.Examples.CreateBeamsColumnsBraces;

namespace BIMBase.Revit.Examples
{
    internal sealed class BraceDialog : Form
    {
        private readonly Document model;
        private readonly ComboBox action = new ComboBox { DropDownStyle = ComboBoxStyle.DropDownList, Dock = DockStyle.Fill };
        private readonly ComboBox material = new ComboBox { DropDownStyle = ComboBoxStyle.DropDownList, Dock = DockStyle.Fill };
        private readonly NumericUpDown width = Field(1, int.MaxValue, 200);
        private readonly NumericUpDown height = Field(1, int.MaxValue, 200);
        private readonly NumericUpDown startOffset = Field(-1000000, 1000000, 0, 2);
        private readonly NumericUpDown endOffset = Field(-1000000, 1000000, 0, 2);
        private readonly CheckBox changeSection = new CheckBox { Text = "同时修改截面", AutoSize = true };
        private readonly CheckBox cross = new CheckBox { Text = "X 形交叉撑", AutoSize = true };
        private readonly GroupBox options = new GroupBox { Text = "支撑参数", Dock = DockStyle.Fill, Padding = new Padding(8) };
        private readonly Label offsetLabel = Caption("起 / 终端 Z 偏移 (mm)");
        private readonly Label status = new Label { Dock = DockStyle.Fill };
        private readonly Button submit = new Button { Text = "执行", AutoSize = true };
        private bool updating;

        public BracePreview Result { get; private set; }
        public string Verb { get; private set; }

        public BraceDialog(Document model)
        {
            this.model = model;
            Text = "批量管理支撑";
            Font = SystemFonts.MessageBoxFont;
            AutoScaleMode = AutoScaleMode.Dpi;
            StartPosition = FormStartPosition.CenterParent;
            FormBorderStyle = FormBorderStyle.FixedDialog;
            ClientSize = new Size(530, 302);
            MaximizeBox = MinimizeBox = ShowInTaskbar = false;

            var page = new TableLayoutPanel { Dock = DockStyle.Fill, Padding = new Padding(12), ColumnCount = 1, RowCount = 4 };
            foreach (int size in new[] { 34, 155, 48, 39 })
                page.RowStyles.Add(new RowStyle(SizeType.Absolute, size));
            Controls.Add(page);
            action.Items.AddRange(new object[] { "批量补齐支撑", "批量修改全部支撑", "删除全部支撑", "只保留外围支撑" });
            page.Controls.Add(action);
            page.Controls.Add(options);

            var fields = new TableLayoutPanel { Dock = DockStyle.Fill, ColumnCount = 3, RowCount = 4 };
            fields.ColumnStyles.Add(new ColumnStyle(SizeType.Absolute, 145));
            fields.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 50));
            fields.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 50));
            for (int i = 0; i < 4; i++)
                fields.RowStyles.Add(new RowStyle(SizeType.Absolute, 30));
            var sectionLabel = Caption("宽 × 高 (mm)");
            fields.Controls.Add(sectionLabel, 0, 0);
            fields.Controls.Add(width, 1, 0);
            fields.Controls.Add(height, 2, 0);
            fields.Controls.Add(Caption("材料等级"), 0, 1);
            fields.Controls.Add(material, 1, 1);
            fields.SetColumnSpan(material, 2);
            fields.Controls.Add(offsetLabel, 0, 2);
            fields.Controls.Add(startOffset, 1, 2);
            fields.Controls.Add(endOffset, 2, 2);
            fields.Controls.Add(cross, 1, 3);
            fields.Controls.Add(changeSection, 2, 3);
            options.Controls.Add(fields);
            page.Controls.Add(status);
            var footer = new FlowLayoutPanel { Dock = DockStyle.Fill, FlowDirection = FlowDirection.RightToLeft };
            var cancel = new Button { Text = "取消", AutoSize = true, DialogResult = DialogResult.Cancel };
            footer.Controls.Add(cancel);
            footer.Controls.Add(submit);
            page.Controls.Add(footer);
            CancelButton = cancel;
            AcceptButton = submit;

            action.SelectedIndexChanged += (_, __) => SetMode();
            material.SelectedIndexChanged += (_, __) => Preview();
            changeSection.CheckedChanged += (_, __) => {
                width.Enabled = height.Enabled = changeSection.Checked;
                Preview();
            };
            cross.CheckedChanged += (_, __) => Preview();
            foreach (var field in new[] { width, height, startOffset, endOffset })
                field.ValueChanged += (_, __) => Preview();
            submit.Click += (_, __) => Confirm();
            action.SelectedIndex = 0;
        }

        private static NumericUpDown Field(decimal minimum, decimal maximum, decimal value, int decimals = 0) =>
            new NumericUpDown { Dock = DockStyle.Fill, Minimum = minimum, Maximum = maximum, Value = value, DecimalPlaces = decimals };

        private static Label Caption(string text) =>
            new Label { Text = text, Dock = DockStyle.Fill, TextAlign = ContentAlignment.MiddleLeft };

        private void SetMode()
        {
            updating = true;
            bool add = action.SelectedIndex == (int)BraceAction.Add;
            bool edit = action.SelectedIndex == (int)BraceAction.Edit;
            options.Visible = add || edit;
            offsetLabel.Visible = startOffset.Visible = endOffset.Visible = cross.Visible = add;
            changeSection.Visible = edit;
            width.Enabled = height.Enabled = add || changeSection.Checked;
            material.Items.Clear();
            if (edit)
                material.Items.Add("保持现有材料");
            material.Items.AddRange(FrameDialog.Materials);
            material.SelectedIndex = 0;
            updating = false;
            Preview();
        }

        private BraceOptions ReadOptions()
        {
            var mode = (BraceAction)action.SelectedIndex;
            int grade = material.SelectedIndex - (mode == BraceAction.Edit ? 1 : 0);
            return new BraceOptions(mode, (int)width.Value, (int)height.Value,
                grade < 0 ? (StructuralMaterial?)null : (StructuralMaterial)grade,
                mode == BraceAction.Edit && changeSection.Checked, mode == BraceAction.Add && cross.Checked,
                (double)startOffset.Value / MmPerFoot, (double)endOffset.Value / MmPerFoot);
        }

        private void Preview()
        {
            if (updating)
                return;
            try
            {
                var request = ReadOptions();
                Result = model.PreviewBraces(request);
                Verb = request.Action == BraceAction.Add ? "添加" : request.Action == BraceAction.Edit ? "修改" : "删除";
                status.Text = $"预计{Verb} {Result.Count} 根支撑。";
                if (request.Action == BraceAction.KeepPerimeter)
                    status.Text += $" 保留 {Result.Remaining} 根。";
                if (request.Action != BraceAction.Add)
                    status.Text += "\n范围为全工程独立结构支撑，包括手动创建的支撑，排除桁架支撑。";
                submit.Enabled = Result.Count > 0 &&
                    (request.Action != BraceAction.Edit || request.ChangeSection || request.Material.HasValue);
                if (request.Action == BraceAction.Edit && !request.ChangeSection && !request.Material.HasValue)
                    status.Text = "请选择材料或勾选修改截面。";
            }
            catch (InvalidOperationException error)
            {
                status.Text = error.Message;
                submit.Enabled = false;
            }
        }

        private void Confirm()
        {
            Preview();
            if (!submit.Enabled)
                return;
            if (MessageBox.Show(this, status.Text + "\n确定继续吗？", "确认批量管理支撑",
                MessageBoxButtons.YesNo, MessageBoxIcon.Warning, MessageBoxDefaultButton.Button2) != DialogResult.Yes)
                return;
            DialogResult = DialogResult.OK;
            Close();
        }
    }
}
