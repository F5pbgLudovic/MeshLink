// MeshLink - (c) 2026 F5PBG - GPL v3
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Threading;
using System.Windows.Forms;

namespace MeshLink
{
    public class MainForm : Form
    {
        public const string Version = "1.03";
        const string GaulixPage = "https://gaulix.fr/docs-parametrage/";
        readonly bool demo; bool busy; Thread work;
        readonly Panel[] pages = new Panel[4]; readonly FlatKey[] nav = new FlatKey[4];
        readonly List<Control> actions = new List<Control>();
        Label status, sState, sInfo, gState, gInfo, checkState; Bar bar; ListBox log; Label[] checks = new Label[5];
        FlatKey bDriver, bInstall, bRestore, bBeep, bRead, bApply, bCheck, bOpen, bAgain; ComboBox ports; Choice source, mode; Label upState; bool fresh;
        Entry eCall, eShortS, eShortG, ePlace, eUser, ePass, eSsid, eWifi; RadioButton rGaulix, rPublic; CheckBox cBackup; Label lAccount; LinkLabel lnk;
        string seen = "?"; bool filled, searched;

        public MainForm(bool demo, int page)
        {
            this.demo = demo;
            Text = "MeshLink V" + Version + "   @F5PBG 2026";
            Font = Look.F(10); BackColor = Look.Body; ForeColor = Look.Text;
            AutoScaleDimensions = new SizeF(96, 96); AutoScaleMode = AutoScaleMode.Dpi;
            ClientSize = new Size(960, 660); FormBorderStyle = FormBorderStyle.FixedSingle; MaximizeBox = false; StartPosition = FormStartPosition.CenterScreen;
            try { Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath); } catch { }
            SuspendLayout();
            var side = new Panel { Bounds = new Rectangle(0, 0, 200, 660), BackColor = Look.Side }; Controls.Add(side);
            Lab(side, "MeshLink", 20, 22, 170, 34, Look.F(18, true), Look.Text);
            Lab(side, "Version " + Version, 22, 58, 170, 20, Look.F(9), Look.Soft);
            string[] n = { "Appareils", "Réglages", "Vérification", "Applications" };
            for (int i = 0; i < 4; i++)
            {
                int k = i;
                nav[i] = new FlatKey { Nav = true, Text = n[i], Bounds = new Rectangle(12, 104 + i * 50, 176, 42), Font = Look.F(11) };
                nav[i].Click += (s, e) => Show(k); side.Controls.Add(nav[i]);
                pages[i] = new Panel { Bounds = new Rectangle(200, 0, 760, 560), BackColor = Look.Body, Visible = false }; Controls.Add(pages[i]);
            }
            bOpen = Key(side, "Ouvrir l'interface", 12, 324, 176, true, () => Run("Ouverture de l'interface", () => Updater.OpenPc()));
            bAgain = new FlatKey { Text = "Relancer MeshLink", Bounds = new Rectangle(12, 552, 176, 40), Visible = false }; bAgain.Click += (s, e) => Again(); side.Controls.Add(bAgain);
            Lab(side, "@F5PBG 2026\nLicence GPL v3", 22, 610, 170, 40, Look.F(9), Look.Soft);
            status = Lab(this, "Prêt.", 224, 572, 712, 22, Look.F(10), Look.Text);
            bar = new Bar { Bounds = new Rectangle(224, 600, 712, 10), Visible = false }; Controls.Add(bar);
            var j = new LinkLabel { Text = "Ouvrir le journal", Bounds = new Rectangle(224, 622, 200, 22), LinkColor = Look.Soft, ActiveLinkColor = Look.Amber, LinkBehavior = LinkBehavior.HoverUnderline };
            j.LinkClicked += (s, e) => { Log.Write("Journal ouvert"); Process.Start("notepad.exe", "\"" + Log.FilePath + "\""); }; Controls.Add(j);
            PageDevices(pages[0]); PageSettings(pages[1]); PageCheck(pages[2]); PageApps(pages[3]);
            ResumeLayout(false); PerformAutoScale();
            Log.Line += s => { try { if (IsHandleCreated) BeginInvoke((Action)(() => { log.Items.Add(s); if (log.Items.Count > 400) log.Items.RemoveAt(0); log.TopIndex = log.Items.Count - 1; })); } catch (InvalidOperationException) { } };
            var t = new System.Windows.Forms.Timer { Interval = 1500, Enabled = true }; t.Tick += (s, e) => Scan();
            Load += (s, e) => { Log.Write("MeshLink " + Version + " démarré"); Scan(); if (!demo) new Thread(() => { Updater.Clean(); if (Memo.Get("maj") != "manuelle") Auto(); }) { IsBackground = true }.Start(); };
            FormClosing += (s, e) => { if (busy && MessageBox.Show(this, "Une opération est en cours. L'interrompre peut laisser l'appareil à moitié réglé.\nQuitter quand même ?", "MeshLink", MessageBoxButtons.YesNo, MessageBoxIcon.Warning) == DialogResult.No) e.Cancel = true; };
            Show(Math.Max(0, Math.Min(3, page)));
        }
        void Show(int k) { for (int i = 0; i < 4; i++) { pages[i].Visible = i == k; nav[i].On = i == k; nav[i].Invalidate(); } }
        static Label Lab(Control p, string t, int x, int y, int w, int h, Font f, Color c)
        {
            var l = new Label { Text = t, Bounds = new Rectangle(x, y, w, h), Font = f, ForeColor = c, BackColor = Color.Transparent, UseMnemonic = false }; p.Controls.Add(l); return l;
        }
        FlatKey Key(Control p, string t, int x, int y, int w, bool main, Action a)
        {
            var b = new FlatKey { Text = t, Bounds = new Rectangle(x, y, w, 40), Main = main }; b.Click += (s, e) => a(); p.Controls.Add(b); actions.Add(b); return b;
        }
        Entry Field(Control p, string t, int x, int y, int w, bool secret = false)
        {
            Lab(p, t, x, y, w, 20, Look.F(9.5f), Look.Soft);
            var e = new Entry { Bounds = new Rectangle(x, y + 22, w, 34) }; e.Box.UseSystemPasswordChar = secret; e.Box.AccessibleName = t; p.Controls.Add(e); return e;
        }
        void PageDevices(Panel p)
        {
            Lab(p, "Vos appareils", 24, 20, 600, 34, Look.F(17, true), Look.Text);
            Lab(p, "En USB, ou par le réseau Ethernet pour la passerelle. Vissez les antennes LoRa avant d'alimenter.", 24, 56, 710, 22, Look.F(10), Look.Soft);
            var a = new CardPanel { Bounds = new Rectangle(24, 92, 712, 300) }; p.Controls.Add(a);
            var img = Assembly.GetExecutingAssembly().GetManifestResourceStream("ecran.png");
            if (img != null) a.Controls.Add(new PictureBox { Image = Image.FromStream(img), SizeMode = PictureBoxSizeMode.Zoom, Bounds = new Rectangle(20, 20, 260, 260), BackColor = Look.Card });
            Lab(a, "Écran SenseCAP Indicator", 304, 18, 390, 28, Look.F(13, true), Look.Text);
            sState = Lab(a, "", 304, 48, 390, 22, Look.F(10), Look.Soft); sInfo = Lab(a, "", 304, 72, 390, 44, Look.F(10), Look.Soft);
            ports = new ComboBox { Bounds = new Rectangle(304, 100, 120, 28), DropDownStyle = ComboBoxStyle.DropDownList, Visible = false, AccessibleName = "Port de l'écran" }; a.Controls.Add(ports);
            bDriver = Key(a, "Installer le pilote USB", 304, 134, 388, true, () => Run("Installation du pilote", () => { new Installer { Progress = Prog }.Driver(); return "Pilote installé. Débranchez puis rebranchez l'écran s'il n'apparaît pas."; }));
            bInstall = Key(a, "Installer l'interface MeshLink", 304, 134, 388, true, Install);
            cBackup = new CheckBox { Text = "Sauvegarder d'abord tout l'écran (13 minutes)", Bounds = new Rectangle(306, 180, 388, 24), BackColor = Look.Card, ForeColor = Look.Soft }; a.Controls.Add(cBackup); actions.Add(cBackup);
            bRestore = Key(a, "Restaurer une sauvegarde", 304, 236, 222, false, Restore);
            bBeep = Key(a, "Essayer le buzzer", 536, 236, 156, false, () => Run("Essai du buzzer", Beep));
            var g = new CardPanel { Bounds = new Rectangle(24, 404, 712, 104) }; p.Controls.Add(g);
            Lab(g, "Passerelle RAK10720 WisMesh Ethernet", 20, 14, 420, 28, Look.F(13, true), Look.Text);
            gState = Lab(g, "", 20, 44, 420, 22, Look.F(10), Look.Soft); gInfo = Lab(g, "", 20, 68, 460, 24, Look.F(10), Look.Soft);
            bRead = Key(g, "Lire les appareils", 504, 32, 188, false, () => Run("Lecture", ReadAll));
        }
        void PageSettings(Panel p)
        {
            Lab(p, "Réglages", 24, 20, 600, 34, Look.F(17, true), Look.Text);
            eCall = Field(p, "Indicatif ou nom", 24, 68, 224); eShortS = Field(p, "Nom court de l'écran", 268, 68, 224); eShortG = Field(p, "Nom court de la passerelle", 512, 68, 224);
            ePlace = Field(p, "Position publique : locator", 24, 134, 224);
            Lab(p, "Position de la passerelle", 268, 134, 224, 20, Look.F(9.5f), Look.Soft);
            source = new Choice("Fixe, la même que l'écran", "GPS branché dans la passerelle (RAK12500)", "Reçue par Ethernet, de l'application Meshtastic") { Bounds = new Rectangle(268, 156, 468, 34), AccessibleName = "Position de la passerelle" }; p.Controls.Add(source);
            var a = new CardPanel { Bounds = new Rectangle(24, 206, 712, 158) }; p.Controls.Add(a);
            Lab(a, "Réseau", 18, 12, 300, 26, Look.F(12, true), Look.Text);
            rGaulix = new RadioButton { Text = "Gaulix, réseau francophone", Bounds = new Rectangle(20, 42, 250, 24), Checked = true, BackColor = Look.Card }; a.Controls.Add(rGaulix);
            rPublic = new RadioButton { Text = "Serveur public Meshtastic, sans compte", Bounds = new Rectangle(290, 42, 400, 24), BackColor = Look.Card }; a.Controls.Add(rPublic);
            eUser = Field(a, "Identifiant Gaulix", 18, 78, 206); ePass = Field(a, "Mot de passe Gaulix", 238, 78, 206, true);
            lAccount = Lab(a, "Laissez vide pour garder le compte\ndéjà enregistré dans la passerelle.", 460, 82, 244, 40, Look.F(9), Look.Soft);
            lnk = new LinkLabel { Text = "Obtenir un compte", Bounds = new Rectangle(460, 122, 200, 22), LinkColor = Look.Amber, BackColor = Look.Card, LinkBehavior = LinkBehavior.HoverUnderline };
            lnk.LinkClicked += (s, e) => Process.Start(GaulixPage); a.Controls.Add(lnk);
            rGaulix.CheckedChanged += (s, e) => { eUser.Box.Enabled = ePass.Box.Enabled = rGaulix.Checked; lAccount.Visible = lnk.Visible = rGaulix.Checked; };
            var w = new CardPanel { Bounds = new Rectangle(24, 376, 712, 116) }; p.Controls.Add(w);
            Lab(w, "Wi-Fi de l'écran, facultatif", 18, 10, 400, 26, Look.F(12, true), Look.Text);
            eSsid = Field(w, "Nom du réseau", 18, 40, 206); eWifi = Field(w, "Mot de passe Wi-Fi", 238, 40, 206, true);
            Lab(w, "Pour la météo, les indices, les DX\net l'ISS. Le Bluetooth de l'écran\nest coupé quand le Wi-Fi marche.", 460, 40, 244, 60, Look.F(9), Look.Soft);
            bApply = Key(p, "Régler les appareils", 24, 506, 712, true, Apply);
        }
        void PageCheck(Panel p)
        {
            Lab(p, "Vérification", 24, 20, 600, 34, Look.F(17, true), Look.Text);
            checkState = Lab(p, "Écoute les deux appareils pendant deux minutes. Aucun message texte n'est envoyé.", 24, 56, 712, 22, Look.F(10), Look.Soft);
            var a = new CardPanel { Bounds = new Rectangle(24, 92, 712, 172) }; p.Controls.Add(a);
            string[] n = { "Réseau Ethernet de la passerelle", "Liaison avec le serveur Internet", "Liaison radio entre écran et passerelle", "Paquets reçus par Internet", "Stations connues" };
            for (int i = 0; i < 5; i++) { Lab(a, n[i], 20, 14 + i * 30, 340, 24, Look.F(10.5f), Look.Text); checks[i] = Lab(a, "–", 370, 14 + i * 30, 322, 24, Look.F(10.5f), Look.Soft); checks[i].TextAlign = ContentAlignment.TopRight; }
            bCheck = Key(p, "Vérifier", 24, 278, 220, true, () => Run("Vérification", Check));
            var c = new CardPanel { Bounds = new Rectangle(24, 334, 712, 212) }; p.Controls.Add(c);
            log = new ListBox { Bounds = new Rectangle(14, 12, 684, 190), BorderStyle = BorderStyle.None, BackColor = Look.Card, ForeColor = Look.Soft, Font = new Font("Consolas", 9), IntegralHeight = false }; c.Controls.Add(log);
        }
        void PageApps(Panel p)
        {
            Lab(p, "Applications", 24, 20, 600, 34, Look.F(17, true), Look.Text);
            Lab(p, "La même interface que l'écran, sur l'ordinateur et le téléphone. Tous peuvent servir en même temps.", 24, 56, 712, 22, Look.F(10), Look.Soft);
            var a = new CardPanel { Bounds = new Rectangle(24, 92, 712, 104) }; p.Controls.Add(a);
            Lab(a, "Sur cet ordinateur", 20, 14, 440, 28, Look.F(13, true), Look.Text);
            Lab(a, "Messages, stations, horloge et propagation dans une fenêtre.\nTéléphone et ordinateur se partagent la liaison du boîtier.", 20, 44, 450, 44, Look.F(10), Look.Soft);
            Key(a, "Ouvrir l'interface", 504, 32, 188, true, () => Run("Ouverture de l'interface", () => Updater.OpenPc()));
            var t = new CardPanel { Bounds = new Rectangle(24, 208, 712, 196) }; p.Controls.Add(t);
            Lab(t, "Sur un téléphone Android", 20, 14, 440, 28, Look.F(13, true), Look.Text);
            Lab(t, "Photographiez ce code avec le téléphone, ouvrez le lien,\npuis acceptez l'installation.", 20, 46, 470, 44, Look.F(10), Look.Soft);
            Lab(t, "Le téléphone se relie au boîtier par le Wi-Fi de la maison,\nsans passer par l'ordinateur. Il sait aussi le régler.", 20, 96, 470, 44, Look.F(10), Look.Soft);
            var l = new LinkLabel { Text = "Ouvrir la page de téléchargement", Bounds = new Rectangle(20, 152, 300, 22), LinkColor = Look.Amber, BackColor = Look.Card, LinkBehavior = LinkBehavior.HoverUnderline }; l.LinkClicked += (s, e) => Process.Start(Updater.Page); t.Controls.Add(l);
            var img = Assembly.GetExecutingAssembly().GetManifestResourceStream("apk.png");
            if (img != null) t.Controls.Add(new PictureBox { Image = Image.FromStream(img), SizeMode = PictureBoxSizeMode.Zoom, Bounds = new Rectangle(520, 14, 168, 168), BackColor = Color.White, AccessibleName = "Code QR de l'application Android" });
            var u = new CardPanel { Bounds = new Rectangle(24, 416, 712, 128) }; p.Controls.Add(u);
            Lab(u, "Mises à jour", 20, 14, 440, 28, Look.F(13, true), Look.Text);
            upState = Lab(u, "Vous avez la version " + Version + ".", 20, 44, 672, 22, Look.F(10), Look.Soft);
            mode = new Choice("Automatiques, à chaque ouverture", "Manuelles") { Bounds = new Rectangle(20, 78, 320, 34), AccessibleName = "Mises à jour", SelectedIndex = !demo && Memo.Get("maj") == "manuelle" ? 1 : 0 }; u.Controls.Add(mode);
            mode.Changed += () => { if (!demo) Memo.Set("maj", mode.SelectedIndex == 1 ? "manuelle" : "auto"); };
            Key(u, "Rechercher maintenant", 504, 75, 188, false, () => Run("Recherche d'une mise à jour", Search));
        }

        // ---------------------------------------------------------------- mises a jour
        void Ready(string version)
        {
            if (!IsHandleCreated) return;
            BeginInvoke((Action)(() => { fresh = true; bAgain.Visible = true; upState.Text = "Version " + version + " installée. Relancez MeshLink pour l'utiliser."; upState.ForeColor = Look.Good; }));
        }
        string Search()
        {
            if (fresh) return "La nouvelle version est installée. Cliquez sur « Relancer MeshLink ».";
            var f = Updater.Look(); if (f == null) { Set(upState, "Vous avez la dernière version, " + Version + ".", Look.Good); return "MeshLink est à jour."; }
            Updater.Install(f, Prog); Ready(f.Version); return "Version " + f.Version + " installée. Cliquez sur « Relancer MeshLink ».";
        }
        void Auto() // sans rien interrompre : la nouvelle version sert au prochain lancement
        {
            try { Thread.Sleep(3000); var f = Updater.Look(); if (f == null) return; Updater.Install(f, (s, v) => { }); Ready(f.Version); }
            catch (Exception e) { Log.Write("Mise à jour : " + e.Message); }
        }
        void Again() { if (busy) return; Process.Start(Application.ExecutablePath); Close(); }

        // ---------------------------------------------------------------- appareils
        string ScreenPort()
        {
            var l = Devices.Screens();
            if (l.Count < 2) return l.Count == 1 && Devices.ScreenPlugged() ? l[0] : null;
            string chosen = null; Action a = () => chosen = ports.SelectedItem as string;
            if (InvokeRequired) Invoke(a); else a();
            return l.Contains(chosen) ? chosen : null;
        }
        static string GatewayPort() { return Devices.Gateway(); }
        void Scan()
        {
            if (busy) return;
            var list = demo ? new List<string> { "COM19" } : Devices.Screens(); bool plugged = demo || Devices.ScreenPlugged(); string g = demo ? "COM9" : GatewayPort();
            string now = string.Join(",", list) + plugged + g; if (now == seen) return; seen = now;
            if (list.Count > 1) { var old = ports.SelectedItem; ports.Items.Clear(); ports.Items.AddRange(list.ToArray()); if (old != null && list.Contains((string)old)) ports.SelectedItem = old; }
            ports.Visible = list.Count > 1;
            bool ok = list.Count > 0 && plugged, needDriver = plugged && list.Count == 0;
            Set(sState, ok ? (list.Count > 1 ? "Plusieurs ports possibles, choisissez celui de l'écran" : "Branché sur " + list[0]) : needDriver ? "Branché, mais il manque le pilote USB" : "Non branché", ok ? Look.Good : needDriver ? Look.Amber : Look.Soft);
            Set(gState, Lan.Is(g) ? "Reliée par Ethernet, adresse " + g : g != null ? "Branchée sur " + g : "Introuvable en USB et sur le réseau local", g != null ? Look.Good : Look.Soft);
            sInfo.Text = gInfo.Text = "";
            if (demo) { sInfo.Text = "F0ABC, interface MeshLink 1.03"; gInfo.Text = "F0ABC, Meshtastic 2.6.11"; eCall.Box.Text = "F0ABC"; eShortS.Box.Text = "0ABC"; eShortG.Box.Text = "ABCG"; ePlace.Box.Text = "JN18eu"; }
            bDriver.Visible = needDriver; bInstall.Visible = !needDriver; bInstall.Text = !demo && Installer.ScreenLate ? "Mettre à jour l'interface de l'écran" : "Installer l'interface MeshLink"; bOpen.Enabled = Updater.HasPc; bInstall.Enabled = bRestore.Enabled = cBackup.Enabled = ok; bBeep.Enabled = plugged;
            bApply.Enabled = bCheck.Enabled = ok || g != null;
            if (g == null && !searched && !demo) Run("Recherche de la passerelle sur le réseau", () => Lan.Search() != null ? "Passerelle trouvée sur le réseau." : "Prêt."); // une fois : chaque recherche prend la place de l'application Meshtastic
            searched = true;
        }
        void Set(Label l, string t, Color c)
        {
            if (InvokeRequired) { Invoke((Action)(() => Set(l, t, c))); return; }
            l.Text = t; l.ForeColor = c;
        }
        void Prog(string t, int v)
        {
            if (InvokeRequired) { try { BeginInvoke((Action)(() => Prog(t, v))); } catch (InvalidOperationException) { } return; }
            if (!busy) return;
            status.Text = t; status.ForeColor = Look.Text; bar.Value = v;
        }
        void Run(string name, Func<string> job)
        {
            if (busy || demo) return;
            busy = true; bar.Value = -1; bar.Visible = true; status.ForeColor = Look.Text; status.Text = name;
            foreach (var c in actions) c.Enabled = false;
            work = new Thread(() =>
            {
                string msg; bool ok = true;
                try { using (new Turn()) msg = job(); } catch (Exception e) { ok = false; msg = e.Message; Log.Write(name + " : " + e.GetType().Name + " " + e.Message); }
                if (ok) Log.Write(msg);
                try
                {
                    BeginInvoke((Action)(() =>
                    {
                        busy = false; bar.Visible = false; status.Text = msg; status.ForeColor = ok ? Look.Good : Look.Bad;
                        foreach (var c in actions) c.Enabled = true;
                        string a = sInfo.Text, b = gInfo.Text; seen = "?"; Scan(); sInfo.Text = a; gInfo.Text = b;
                    }));
                }
                catch (InvalidOperationException) { }
            }) { IsBackground = true };
            work.Start();
        }
        static string Describe(Link l) { return l.Owner.S(2) + ", Meshtastic " + l.Version; }
        string ReadAll()
        {
            string s = ScreenPort(), g = GatewayPort();
            if (g == null || Lan.Is(g)) { Prog("Recherche de la passerelle sur le réseau", -1); Lan.Search(); g = GatewayPort(); }
            if (s != null) using (var l = Setup.Connect(ScreenPort, 25)) { Set(sInfo, Describe(l), Look.Soft); Fill(l, false); }
            if (g != null) using (var l = Setup.Connect(GatewayPort, 25)) { Set(gInfo, Describe(l), Look.Soft); Fill(l, true); }
            if (s == null && g == null) throw new Exception("Aucun appareil trouvé. Branchez-le en USB, ou reliez la passerelle au même réseau que ce PC.");
            return "Appareils lus. Les réglages sont préremplis.";
        }
        // Preremplit sans jamais montrer les mots de passe
        void Fill(Link l, bool gateway)
        {
            Invoke((Action)(() =>
            {
                Action<Entry, string> put = (e, v) => { if (e.Box.Text == "") e.Box.Text = v; };
                put(eCall, l.Owner.S(2)); put(gateway ? eShortG : eShortS, l.Owner.S(3));
                if (l.OwnPosition.Has(1)) put(ePlace, ((int)(uint)l.OwnPosition.U(1) / 1e7).ToString("0.0000", System.Globalization.CultureInfo.InvariantCulture) + ", " + ((int)(uint)l.OwnPosition.U(2) / 1e7).ToString("0.0000", System.Globalization.CultureInfo.InvariantCulture));
                PB c; if (gateway && !filled && l.Config.TryGetValue(2, out c)) source.SelectedIndex = Setup.Source(c);
                PB q; if (gateway && l.Module.TryGetValue(1, out q) && !filled) { filled = true; if (q.S(2) == "mqtt.meshtastic.org") rPublic.Checked = true; }
            }));
        }
        void Install()
        {
            if (busy || demo) return;
            string file = null;
            if (cBackup.Checked) using (var d = new SaveFileDialog { Filter = "Sauvegarde de l'écran|*.bin", FileName = "ecran-" + DateTime.Now.ToString("yyyy-MM-dd") + ".bin" }) { if (d.ShowDialog(this) != DialogResult.OK) return; file = d.FileName; }
            var port = ScreenPort(); if (port == null) { status.Text = "Choisissez d'abord le port de l'écran."; return; }
            Run("Lecture de l'écran", () =>
            {
                bool keep = false;
                try { using (var l = Setup.Connect(ScreenPort, 12)) keep = l.Env == "seeed-sensecap-indicator-tft"; } catch (Exception e) { Log.Write("Écran : " + e.Message); }
                if (!keep && !Ask("L'écran n'a pas encore Meshtastic avec affichage. Tout son contenu va être effacé et remplacé.\n\nContinuer ?")) return "Installation annulée. Rien n'a été modifié.";
                var i = new Installer { Progress = Prog };
                if (file != null) i.Backup(port, file);
                if (keep) i.Update(port); else i.Full(port);
                string sound = ""; // le reveil marche sans le son si cette etape echoue
                try { if (!Installer.BuzzerReady(Devices.Buzzers().First())) i.Buzzer(); } catch (Exception e) { Log.Write("Buzzer : " + e.Message); sound = " Le son du réveil n'a pas pu être installé."; }
                Prog("Redémarrage de l'écran", -1); Thread.Sleep(12000);
                using (var l = Setup.Connect(ScreenPort, 90)) { l.Admin(Setup.TimeNow(), false, 2); Set(sInfo, Describe(l), Look.Soft); }
                return (keep ? "Interface MeshLink installée. Vos réglages sont conservés." : "Interface MeshLink installée. Passez maintenant à la page Réglages.") + sound;
            });
        }
        string Beep()
        {
            var p = Devices.Buzzers().First();
            if (!Installer.BuzzerReady(p)) return "Le programme du buzzer n'est pas installé. Cliquez sur « Installer l'interface MeshLink ».";
            if (!Installer.AskBuzzer(p, "b", 3000, "beep ").Contains("beep ")) throw new Exception("Le second processeur n'a pas répondu.");
            return "Bip envoyé. Vous devez l'avoir entendu.";
        }
        bool Ask(string t) { bool r = false; Invoke((Action)(() => r = MessageBox.Show(this, t, "MeshLink", MessageBoxButtons.YesNo, MessageBoxIcon.Warning, MessageBoxDefaultButton.Button2) == DialogResult.Yes)); return r; }
        void Restore()
        {
            if (busy || demo) return;
            string file; using (var d = new OpenFileDialog { Filter = "Sauvegarde complète de l'écran|*.bin" }) { if (d.ShowDialog(this) != DialogResult.OK) return; file = d.FileName; }
            if (new FileInfo(file).Length != 8388608) { status.Text = "Ce fichier n'est pas une sauvegarde complète de l'écran (8 Mo)."; status.ForeColor = Look.Bad; return; }
            if (!Ask("Remettre l'écran exactement comme dans cette sauvegarde ?\nSon contenu actuel sera effacé.")) return;
            var port = ScreenPort(); if (port == null) { status.Text = "Choisissez d'abord le port de l'écran."; return; }
            Run("Restauration", () => { new Installer { Progress = Prog }.Restore(port, file);
                Prog("Redémarrage de l'écran", -1); Thread.Sleep(12000); // la sauvegarde ne contient pas l'heure
                try { using (var l = Setup.Connect(ScreenPort, 60)) { l.Admin(Setup.TimeNow(), false, 2); Set(sInfo, Describe(l), Look.Soft); } } catch (Exception e) { Log.Write("Mise à l'heure : " + e.Message); }
                return "Sauvegarde restaurée."; });
        }
        void Apply()
        {
            if (busy || demo) return;
            var s = new Settings { Call = eCall.Box.Text.Trim(), ShortScreen = eShortS.Box.Text.Trim(), ShortGateway = eShortG.Box.Text.Trim(), MqttUser = eUser.Box.Text.Trim(), MqttPass = ePass.Box.Text, Ssid = eSsid.Box.Text, WifiPass = eWifi.Box.Text, Gaulix = rGaulix.Checked, GatewayPlace = source.SelectedIndex };
            bool hs = ScreenPort() != null, hg = GatewayPort() != null; string err = s.Check(hs, hg);
            if (err == null && !Settings.ParsePlace(ePlace.Box.Text, out s.Lat, out s.Lon)) err = "Position : indiquez un locator (JN18) ou une latitude et une longitude (48.85, 2.35).";
            if (err != null) { status.Text = err; status.ForeColor = Look.Bad; return; }
            Run("Réglage", () =>
            {
                if (hs) Setup.Apply(ScreenPort, s, false, Prog);
                if (hg) Setup.Apply(GatewayPort, s, true, Prog);
                Invoke((Action)(() => { ePass.Box.Text = ""; eWifi.Box.Text = ""; }));
                return "Appareils réglés et relus. Passez à la page Vérification.";
            });
        }
        string Check()
        {
            for (int i = 0; i < 5; i++) Set(checks[i], "…", Look.Soft);
            return Checker.Run(ScreenPort() != null ? (Func<string>)ScreenPort : null, GatewayPort() != null ? (Func<string>)GatewayPort : null, Prog, (i, t, ok) => Set(checks[i], t, ok ? Look.Good : Look.Amber), 120);
        }
    }

    public static class Checker
    {
        /// <summary>Ecoute les appareils ; chaque ligne du bilan est donnee des qu'elle est connue.</summary>
        public static string Run(Func<string> sp, Func<string> gp, Action<string, int> prog, Action<int, string, bool> say, int seconds)
        {
            Link s = null, g = null; bool net = false, mq = false, direct = false;
            try
            {
                if (sp != null) { prog("Connexion à l'écran", -1); s = Setup.Connect(sp, 40); s.Admin(Setup.TimeNow(), false, 2); }
                if (gp != null) { prog("Connexion à la passerelle", -1); g = Setup.Connect(gp, 40); g.Admin(Setup.TimeNow(), false, 2); }
                int fromS = 0, fromG = 0;
                if (g != null && s != null) { uint a = s.Me, b = g.Me; g.Packet += (f, m, d) => { if (f == a && !m) fromS++; }; s.Packet += (f, m, d) => { if (f == b && !m) fromG++; }; }
                if (g == null) { say(0, "passerelle introuvable", false); say(1, "passerelle introuvable", false); }
                if (g == null || s == null) say(2, "il faut les deux appareils", false);
                var start = DateTime.UtcNow; int step = -1, asked = 0;
                while (true)
                {
                    int t = (int)(DateTime.UtcNow - start).TotalSeconds; if (t >= seconds) break;
                    prog("Écoute, encore " + (seconds - t) + " s", t * 100 / seconds);
                    if (t / 15 != step)
                    {
                        step = t / 15;
                        if (g != null)
                            try { var e = g.Status().M(2).M(1); net = e.B(2); mq = e.B(3); say(0, net ? "connecté" : "câble non détecté", net); say(1, mq ? "connecté" : "pas encore connecté", mq); }
                            catch (TimeoutException) { say(0, "pas de réponse", false); }
                        if (g != null && s != null && asked < 6 && !(fromS > 0 && fromG > 0)) { if (asked++ % 2 == 0) s.Announce(); else g.Announce(); }
                    }
                    if (g != null && s != null) { direct = fromS > 0 && fromG > 0; say(2, direct ? "dans les deux sens" : fromS > 0 ? "écran vers passerelle seulement" : fromG > 0 ? "passerelle vers écran seulement" : "essai en cours", direct); }
                    var q = g ?? s; int n = q.MqttPackets, k = q.Snapshot().Length - 1;
                    say(3, n == 0 ? "aucun pour le moment" : n.ToString(), n > 0); say(4, Math.Max(0, k).ToString(), k > 0);
                    Thread.Sleep(500);
                }
                string r = "Bilan : Ethernet " + (net ? "oui" : "non") + ", serveur " + (mq ? "oui" : "non") + ", radio " + (direct ? "deux sens" : fromS + "/" + fromG) + ", paquets Internet passerelle " + (g == null ? 0 : g.MqttPackets) + ", écran " + (s == null ? 0 : s.MqttPackets);
                Log.Write(r);
                return mq && (direct || s == null) ? "Tout fonctionne." : "Vérification terminée. Les lignes orange indiquent ce qui manque.";
            }
            finally { if (s != null) s.Dispose(); if (g != null) g.Dispose(); }
        }
    }
}
