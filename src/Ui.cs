// MeshLink V1.00 - (c) 2026 F5PBG - GPL v3
using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Text;
using System.Windows.Forms;

namespace MeshLink
{
    public static class Look
    {
        public static readonly Color Body = Color.FromArgb(13, 16, 20), Side = Color.FromArgb(18, 22, 27), Card = Color.FromArgb(24, 29, 34), Key = Color.FromArgb(38, 45, 52),
            Rule = Color.FromArgb(44, 53, 61), Text = Color.FromArgb(240, 243, 245), Soft = Color.FromArgb(151, 164, 173), Amber = Color.FromArgb(255, 176, 58), Good = Color.FromArgb(123, 224, 138), Bad = Color.FromArgb(255, 106, 77);
        public static Font F(float size, bool bold = false) { return new Font(bold ? "Segoe UI Semibold" : "Segoe UI", size); }
        public static GraphicsPath Round(RectangleF r, float q)
        {
            var p = new GraphicsPath(); q *= 2;
            p.AddArc(r.X, r.Y, q, q, 180, 90); p.AddArc(r.Right - q, r.Y, q, q, 270, 90); p.AddArc(r.Right - q, r.Bottom - q, q, q, 0, 90); p.AddArc(r.X, r.Bottom - q, q, q, 90, 90);
            p.CloseFigure(); return p;
        }
    }
    /// <summary>Panneau arrondi.</summary>
    public class CardPanel : Panel
    {
        public CardPanel() { DoubleBuffered = true; ResizeRedraw = true; BackColor = Look.Card; }
        protected override void OnPaintBackground(PaintEventArgs e)
        {
            e.Graphics.Clear(Parent == null ? Look.Body : Parent.BackColor);
            e.Graphics.SmoothingMode = SmoothingMode.AntiAlias;
            using (var p = Look.Round(new RectangleF(.5f, .5f, Width - 1.5f, Height - 1.5f), 12))
            using (var b = new SolidBrush(BackColor)) using (var n = new Pen(Look.Rule)) { e.Graphics.FillPath(b, p); e.Graphics.DrawPath(n, p); }
        }
    }
    public class FlatKey : Button
    {
        public bool Main, Nav, On; bool over;
        public FlatKey() { SetStyle(ControlStyles.UserPaint | ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer, true); Cursor = Cursors.Hand; Font = Look.F(10); }
        protected override void OnMouseEnter(EventArgs e) { over = true; Invalidate(); base.OnMouseEnter(e); }
        protected override void OnMouseLeave(EventArgs e) { over = false; Invalidate(); base.OnMouseLeave(e); }
        protected override void OnPaint(PaintEventArgs e)
        {
            var g = e.Graphics; g.Clear(Parent.BackColor); g.SmoothingMode = SmoothingMode.AntiAlias;
            Color b = Nav ? (On ? Look.Key : over ? Look.Card : Parent.BackColor) : Main ? Look.Amber : Look.Key;
            if (over && !Nav) b = ControlPaint.Light(b, .15f);
            if (!Enabled) b = Look.Card;
            using (var p = Look.Round(new RectangleF(.5f, .5f, Width - 1.5f, Height - 1.5f), 9)) using (var s = new SolidBrush(b)) g.FillPath(s, p);
            if (Nav && On) using (var s = new SolidBrush(Look.Amber)) g.FillRectangle(s, 0, Height / 4, Math.Max(3, Height / 14), Height / 2);
            if (Focused && ShowFocusCues) using (var p = Look.Round(new RectangleF(2, 2, Width - 5, Height - 5), 7)) using (var n = new Pen(Main ? Look.Body : Look.Amber)) g.DrawPath(n, p);
            var r = Nav ? new Rectangle(Height / 2, 0, Width - Height / 2, Height) : ClientRectangle;
            TextRenderer.DrawText(g, Text, Font, r, !Enabled ? Color.FromArgb(95, 106, 114) : Main ? Color.FromArgb(24, 20, 14) : Look.Text, TextFormatFlags.VerticalCenter | TextFormatFlags.EndEllipsis | (Nav ? TextFormatFlags.Left : TextFormatFlags.HorizontalCenter));
        }
    }
    /// <summary>Zone de saisie dans un cadre arrondi.</summary>
    public class Entry : Panel
    {
        public readonly TextBox Box = new TextBox { BorderStyle = BorderStyle.None, BackColor = Look.Body, ForeColor = Look.Text, Font = Look.F(11) };
        public Entry() { DoubleBuffered = true; BackColor = Look.Body; Controls.Add(Box); Cursor = Cursors.IBeam; Click += (s, e) => Box.Focus(); Box.GotFocus += (s, e) => Invalidate(); Box.LostFocus += (s, e) => Invalidate(); Box.EnabledChanged += (s, e) => Invalidate(); }
        protected override void OnLayout(LayoutEventArgs e) { base.OnLayout(e); int m = Height / 4; Box.SetBounds(m, (Height - Box.Height) / 2, Width - 2 * m, Box.Height); }
        protected override void OnPaint(PaintEventArgs e)
        {
            e.Graphics.Clear(Parent.BackColor); e.Graphics.SmoothingMode = SmoothingMode.AntiAlias;
            using (var p = Look.Round(new RectangleF(.5f, .5f, Width - 1.5f, Height - 1.5f), 7)) using (var b = new SolidBrush(BackColor)) using (var n = new Pen(Box.Focused ? Look.Amber : Look.Rule)) { e.Graphics.FillPath(b, p); e.Graphics.DrawPath(n, p); }
        }
    }
    /// <summary>Liste de choix dans le style des champs : clic, espace ou fleches.</summary>
    public class Choice : Control
    {
        readonly string[] items; int index; public event Action Changed;
        public Choice(params string[] list) { items = list; DoubleBuffered = true; SetStyle(ControlStyles.Selectable, true); TabStop = true; Cursor = Cursors.Hand; Font = Look.F(11); AccessibleRole = AccessibleRole.ComboBox; }
        public int SelectedIndex { get { return index; } set { index = Math.Max(0, Math.Min(items.Length - 1, value)); AccessibleDescription = items[index]; Invalidate(); } }
        void Said() { var c = Changed; if (c != null) c(); }
        void Open()
        {
            var m = new ContextMenuStrip { BackColor = Look.Card, ForeColor = Look.Text, Font = Font, ShowImageMargin = false, Renderer = new ToolStripProfessionalRenderer(new Dark()) { RoundedEdges = false } };
            for (int i = 0; i < items.Length; i++) { int k = i; var t = new ToolStripMenuItem(items[i]) { AutoSize = false, Size = new Size(Width - 2, 34), ForeColor = i == index ? Look.Amber : Look.Text }; t.Click += (s, e) => { SelectedIndex = k; Said(); }; m.Items.Add(t); }
            m.Closed += (s, e) => BeginInvoke((Action)m.Dispose); m.Show(this, 0, Height + 2);
        }
        protected override void OnClick(EventArgs e) { Focus(); Open(); base.OnClick(e); }
        protected override bool IsInputKey(Keys k) { return k == Keys.Up || k == Keys.Down || base.IsInputKey(k); }
        protected override void OnKeyDown(KeyEventArgs e) { if (e.KeyCode == Keys.Up) { SelectedIndex--; Said(); } else if (e.KeyCode == Keys.Down) { SelectedIndex++; Said(); } else if (e.KeyCode == Keys.Space || e.KeyCode == Keys.Enter) Open(); base.OnKeyDown(e); }
        protected override void OnGotFocus(EventArgs e) { Invalidate(); base.OnGotFocus(e); }
        protected override void OnLostFocus(EventArgs e) { Invalidate(); base.OnLostFocus(e); }
        protected override void OnPaint(PaintEventArgs e)
        {
            e.Graphics.Clear(Parent.BackColor); e.Graphics.SmoothingMode = SmoothingMode.AntiAlias;
            using (var p = Look.Round(new RectangleF(.5f, .5f, Width - 1.5f, Height - 1.5f), 7)) using (var b = new SolidBrush(Look.Body)) using (var n = new Pen(Focused ? Look.Amber : Look.Rule)) { e.Graphics.FillPath(b, p); e.Graphics.DrawPath(n, p); }
            TextRenderer.DrawText(e.Graphics, items[index], Font, new Rectangle(Height / 4 - 2, 0, Width - 36, Height), Look.Text, TextFormatFlags.VerticalCenter | TextFormatFlags.EndEllipsis | TextFormatFlags.NoPrefix);
            using (var n = new Pen(Look.Soft, 2)) e.Graphics.DrawLines(n, new[] { new Point(Width - 24, Height / 2 - 2), new Point(Width - 19, Height / 2 + 3), new Point(Width - 14, Height / 2 - 2) });
        }
        class Dark : ProfessionalColorTable
        {
            public override Color ToolStripDropDownBackground { get { return Look.Card; } }
            public override Color MenuBorder { get { return Look.Rule; } }
            public override Color MenuItemBorder { get { return Look.Rule; } }
            public override Color MenuItemSelected { get { return Look.Rule; } }
        }
    }
    public class Bar : Control
    {
        int v; public int Value { set { v = value; Invalidate(); } }
        public Bar() { DoubleBuffered = true; var t = new Timer { Interval = 40, Enabled = true }; t.Tick += (s, e) => { if (v < 0 && Visible) Invalidate(); }; Disposed += (s, e) => t.Dispose(); }
        protected override void OnPaint(PaintEventArgs e)
        {
            var g = e.Graphics; g.Clear(Parent.BackColor); g.SmoothingMode = SmoothingMode.AntiAlias;
            using (var p = Look.Round(new RectangleF(0, 0, Width - 1, Height - 1), (Height - 1) / 2f)) using (var b = new SolidBrush(Look.Key)) g.FillPath(b, p);
            float w = v < 0 ? Width / 4f : Math.Max(Height, (Width - 1) * v / 100f), x = v < 0 ? (Environment.TickCount & 0x7fffffff) / 5 % (Width + (int)w) - w : 0;
            using (var c = Look.Round(new RectangleF(0, 0, Width - 1, Height - 1), (Height - 1) / 2f)) g.SetClip(c);
            using (var p = Look.Round(new RectangleF(x, 0, w, Height - 1), (Height - 1) / 2f)) using (var b = new SolidBrush(Look.Amber)) g.FillPath(b, p);
        }
    }
}
