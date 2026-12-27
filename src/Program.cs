// MeshLink - (c) 2026 F5PBG - GPL v3
using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Text;
using System.Threading;
using System.Windows.Forms;

[assembly: AssemblyTitle("MeshLink")]
[assembly: AssemblyProduct("MeshLink")]
[assembly: AssemblyDescription("Installation d'un écran SenseCAP Indicator et d'une passerelle RAK10720")]
[assembly: AssemblyCopyright("© 2026 F5PBG, GPL v3")]
[assembly: AssemblyVersion("1.2.0.0")]
[assembly: AssemblyFileVersion("1.2.0.0")]

namespace MeshLink
{
    static class Program
    {
        // /page N : page ouverte au depart ; /demo : appareils fictifs pour les captures ;
        // /diag fichier : etat des appareils (sans aucun secret) ; /ecoute fichier : verification sans fenetre ; /test fichier : essais internes ; /maj fichier : mise a jour de l'ecran ; /regler fichier : reecrit a l'identique les reglages de la passerelle (avec /essai : change la source de la position puis la remet) ; /buzzer fichier [/uf2 programme] : installe le programme du buzzer s'il manque, puis un bip
        [STAThread]
        static int Main(string[] a)
        {
            Func<string, string> val = k => { int i = Array.IndexOf(a, k); return i >= 0 && i + 1 < a.Length ? a[i + 1] : null; };
            Updater.Server = val("/depot"); // essais : faux serveur de mises a jour, sur ce PC seulement
            if (val("/chercher") != null) return Report(val("/chercher"), w => { var n = Updater.Look(); if (n == null) { w("à jour"); return; } Updater.Install(n, (t, v) => { }); w("version " + n.Version + " en place"); });
            if (val("/interface") != null) return Report(val("/interface"), w => w(Updater.OpenPc(false)));
            if (val("/test") != null) return Report(val("/test"), Test);
            if (val("/diag") != null) return Report(val("/diag"), Diag);
            if (val("/ecoute") != null) return Report(val("/ecoute"), w => { Func<string> s = () => Devices.Screens().Count == 1 && Devices.ScreenPlugged() ? Devices.Screens()[0] : null, g = Devices.Gateway; if (g() == null) Lan.Search(); var r = new string[5]; w(Checker.Run(s() == null ? null : s, g() == null ? null : g, (t, v) => { }, (i, t, ok) => r[i] = t, 60)); w(string.Join(" | ", r)); });
            if (val("/maj") != null) return Report(val("/maj"), w => // mise a jour de l'ecran sans fenetre, reglages conserves
            {
                var l = Devices.Screens(); if (l.Count != 1 || !Devices.ScreenPlugged()) throw new Exception("il faut un seul écran branché");
                using (var k = Setup.Connect(() => l[0], 25)) if (k.Env != "seeed-sensecap-indicator-tft") throw new Exception("écran sans Meshtastic avec affichage");
                new Installer().Update(l[0]); w("écriture terminée"); Thread.Sleep(12000);
                using (var k = Setup.Connect(() => l[0], 90)) w("redémarré : " + k.Owner.S(2) + ", Meshtastic " + k.Version + ", " + k.Snapshot().Length + " stations");
            });
            if (val("/regler") != null) return Report(val("/regler"), w => // essai de l'ecriture : ne change rien, s'arrete si quelque chose devait changer
            {
                if (Devices.Gateway() == null) Lan.Search(); if (Devices.Gateway() == null) throw new Exception("passerelle introuvable");
                Settings s; Dictionary<string, string> before; w("liaison : " + (Lan.Is(Devices.Gateway()) ? "Ethernet" : "USB"));
                using (var k = Setup.Connect(Devices.Gateway, 40, true))
                {
                    s = Setup.Current(k); before = Print(k); var c = Setup.Changes(k, s, true);
                    if (c.Count > 0) throw new Exception("rien n'est écrit, ces réglages changeraient : " + string.Join(", ", c));
                }
                if (a.Contains("/essai")) // vrai changement, puis retour
                {
                    int old = s.GatewayPlace; s.GatewayPlace = old == 2 ? 0 : 2;
                    try { Setup.Apply(Devices.Gateway, s, true, (t, v) => { }); using (var k = Setup.Connect(Devices.Gateway, 40, true)) w("source de la position : " + old + " devenue " + Setup.Current(k).GatewayPlace); }
                    finally { s.GatewayPlace = old; }
                }
                var t0 = DateTime.UtcNow; Setup.Apply(Devices.Gateway, s, true, (t, v) => { }); w("écrit, redémarré et relu en " + (int)(DateTime.UtcNow - t0).TotalSeconds + " s");
                using (var k = Setup.Connect(Devices.Gateway, 40, true)) { var now = Print(k); var d = before.Keys.Union(now.Keys).Where(x => !before.ContainsKey(x) || !now.ContainsKey(x) || before[x] != now[x]).ToArray(); w(d.Length == 0 ? "identique : " + now.Count + " blocs de réglages" : "DIFFÉRENT : " + string.Join(", ", d)); }
            });
            if (val("/faux") != null) Log.FilePath = val("/faux") + ".journal";
            if (val("/faux") != null) return Report(val("/faux"), w => // fausse passerelle de ce PC seulement : [/passe mot de passe du compte] [/reseau n : 127.0.n.1]
            {
                var s = new Settings { Call = "F0ABC Essai", ShortGateway = "ABCG", Gaulix = true, MqttUser = "f0abc", MqttPass = val("/passe") ?? "", Lat = 48.5, Lon = 3 };
                if (s.MqttPass == "") s.MqttUser = ""; var t0 = DateTime.UtcNow;
                try { Setup.Apply(() => "127.0." + (val("/reseau") ?? "0") + ".1", s, true, (t, v) => { }); w("tout est conforme"); } catch (Exception e) { w(e.Message); }
                w((int)(DateTime.UtcNow - t0).TotalSeconds + " s");
            });
            if (val("/buzzer") != null) return Report(val("/buzzer"), w =>
            {
                var l = Devices.Buzzers(); if (l.Count != 1) throw new Exception("il faut un seul écran branché");
                if (val("/uf2") != null || !Installer.BuzzerReady(l[0])) { new Installer().Buzzer(val("/uf2")); w("programme écrit"); }
                l = Devices.Buzzers(); w("programme MeshLink présent : " + Installer.BuzzerReady(l[0]));
                w("bip : " + Installer.AskBuzzer(l[0], "b", 3000, "beep ").Contains("beep 400 ms"));
            });
            Application.EnableVisualStyles(); Application.SetCompatibleTextRenderingDefault(false);
            int p; int.TryParse(val("/page"), out p);
            var f = new MainForm(a.Contains("/demo"), p); var shot = val("/photo"); // [/attente secondes] image de la fenetre, puis fermeture
            if (shot != null)
            {
                f.ShowInTaskbar = false; f.StartPosition = FormStartPosition.Manual;
                var e = Screen.AllScreens.FirstOrDefault(x => !x.Primary && x.Bounds.Width > x.Bounds.Height) ?? Screen.PrimaryScreen; f.Location = e.WorkingArea.Location;
                var t = new System.Windows.Forms.Timer { Interval = val("/attente") == null ? 1200 : int.Parse(val("/attente")) * 1000, Enabled = true };
                t.Tick += (o, x) => { t.Stop(); using (var b = new System.Drawing.Bitmap(f.Width, f.Height)) { f.DrawToBitmap(b, new System.Drawing.Rectangle(0, 0, f.Width, f.Height)); b.Save(shot); } f.Close(); };
            }
            Application.Run(f);
            return 0;
        }
        static int Report(string file, Action<Action<string>> job)
        {
            var b = new StringBuilder(); int code = 0;
            try { using (new Turn()) job(s => b.AppendLine(s)); } catch (Exception e) { b.AppendLine("ERREUR " + e.Message); code = 1; }
            File.WriteAllText(file, b.ToString(), Encoding.UTF8); return code;
        }
        // Empreintes en memoire seulement, pour comparer sans rien montrer
        static Dictionary<string, string> Print(Link l)
        {
            var r = new Dictionary<string, string>(); Func<PB, string> h = m => { using (var x = System.Security.Cryptography.SHA256.Create()) return Convert.ToBase64String(x.ComputeHash(m.Bytes())); };
            foreach (var c in l.Config) r["réglage " + c.Key] = h(c.Value); foreach (var c in l.Module) r["module " + c.Key] = h(c.Value);
            for (int i = 0; i < 8; i++) if (l.Channels[i] != null) r["canal " + i] = h(l.Channels[i]);
            r["nom"] = h(l.Owner); r["position"] = h(new PB().SetFix(1, (uint)l.OwnPosition.U(1)).SetFix(2, (uint)l.OwnPosition.U(2))); return r;
        }
        static void Diag(Action<string> w)
        {
            w("MeshLink " + MainForm.Version); w("Ports écran : " + string.Join(",", Devices.Screens()) + " (second processeur vu : " + Devices.ScreenPlugged() + ")"); if (Devices.Gateway() == null) Lan.Search(); w("Passerelle : " + (Devices.Gateway() ?? "introuvable"));
            var l = new List<string>(); if (Devices.ScreenPlugged()) l.AddRange(Devices.Screens().Take(1)); if (Devices.Gateway() != null) l.Add(Devices.Gateway());
            foreach (var p in l)
                using (var k = Setup.Connect(() => p, 25))
                {
                    PB c; w(""); w(p + " : " + k.Owner.S(2) + "/" + k.Owner.S(3) + ", Meshtastic " + k.Version + ", " + k.Env + ", matériel " + k.Hardware);
                    if (k.Config.TryGetValue(6, out c)) w("radio : préréglage " + c.U(2) + ", région " + c.U(7) + ", fréquence " + c.F(14) + ", ignore Internet " + c.B(104));
                    if (k.Config.TryGetValue(4, out c)) w("réseau : Wi-Fi " + c.B(1) + ", Ethernet " + c.B(6));
                    if (k.Module.TryGetValue(1, out c)) w("Internet : " + c.B(1) + " " + c.S(2) + ", compte enregistré " + (c.S(3) != ""));
                    for (int i = 0; i < 8; i++) if (k.Channels[i] != null && k.Channels[i].U(3) != 0) w("canal " + i + " : " + k.Channels[i].M(2).S(3) + ", rôle " + k.Channels[i].U(3));
                    w("écran : langue " + k.Ui.U(11) + ", luminosité " + k.Ui.U(2) + ", retour " + k.Ui.U(3) + " s"); w("stations : " + k.Snapshot().Length);
                }
        }
        static void Test(Action<string> w)
        {
            int bad = 0; Action<bool, string> t = (ok, n) => { if (!ok) bad++; w((ok ? "OK     " : "ECHEC  ") + n); };
            var m = new PB().Set(1, 300UL).Set(3, "é").SetF(14, 869.4625f).Set(6, new PB().Set(2, true));
            var r = PB.Parse(m.Bytes());
            t(r.U(1) == 300 && r.S(3) == "é" && r.F(14) == 869.4625f && r.M(6).B(2), "aller-retour protobuf");
            t(BitConverter.ToString(new PB().Set(1, 150UL).Bytes()) == "08-96-01", "codage de reference");
            r.Set(1, 5UL); t(PB.Parse(r.Bytes()).S(3) == "é" && PB.Parse(r.Bytes()).U(1) == 5, "champs conserves");
            t(!r.Set(1, 0UL).Has(1), "zero = champ absent");
            bool e = false; try { PB.Parse(new byte[] { 0x0A, 0x7F, 1 }); } catch (InvalidDataException) { e = true; } t(e, "message tronque refuse");
            double la, lo;
            t(Settings.ParsePlace("JN18", out la, out lo) && la == 48.5 && lo == 3, "locator court");
            t(Settings.ParsePlace("jn18eu", out la, out lo) && Math.Abs(la - 48.854) < .01 && Math.Abs(lo - 2.375) < .01, "locator long");
            t(Settings.ParsePlace("-21.1, 55,5", out la, out lo) && la == -21.1 && lo == 55.5, "latitude et longitude");
            t(!Settings.ParsePlace("Paris", out la, out lo) && !Settings.ParsePlace("", out la, out lo), "position refusee");
            t(new Settings { Call = "F0ABC", ShortScreen = "0ABCD", ShortGateway = "A" }.Check(true, true) != null && new Settings { Call = "F0ABC", ShortScreen = "0ABC" }.Check(true, false) == null, "controle des noms");
            t(new Settings { Call = "F0ABC", ShortGateway = "A", MqttUser = "x" }.Check(false, true) != null, "compte incomplet refuse");
            bool same = true; for (int i = 0; i < 3; i++) same &= Setup.Source(PB.Parse(Setup.Position(new PB().Set(9, 7UL), i).Bytes())) == i && Setup.Position(new PB().Set(9, 7UL), i).U(9) == 7; t(same, "source de la position");
            t(Lan.Is("192.168.1.20") && !Lan.Is("COM9") && !Lan.Is(null) && !Lan.Is("192.168.1.300"), "adresse ou port");
            t(Lan.Private(new byte[] { 192, 168, 1, 1 }) && Lan.Private(new byte[] { 172, 31, 0, 1 }) && !Lan.Private(new byte[] { 172, 32, 0, 1 }) && !Lan.Private(new byte[] { 8, 8, 8, 8 }), "recherche limitee au reseau prive");
            t(Updater.Newer("1.01", "1.00") && Updater.Newer("1.10", "1.9") && !Updater.Newer("1.00", "1.00") && !Updater.Newer("0.99", "1.00"), "ordre des versions");
            string h = new string('a', 64), go = "https://github.com/F5pbgLudovic/MeshLink/releases/download/"; Func<string, string, string, string> js = (tag, dig, url) => "{\"tag_name\":\"" + tag + "\",\"assets\":[{\"name\":\"MeshLink.exe\",\"digest\":" + dig + ",\"browser_download_url\":\"" + url + "\"}]}"; string sha = "\"sha256:" + h + "\"";
            Func<string, bool> no = x => { try { Updater.Parse(x, "MeshLink.exe", go); return false; } catch (Exception) { return true; } };
            t(Updater.Parse(js("v9.01", sha, go + "v9.01/MeshLink.exe"), "MeshLink.exe", go).Sha == h && Updater.Parse(js("v" + MainForm.Version, sha, go + "v1/MeshLink.exe"), "MeshLink.exe", go) == null, "reponse de GitHub lue");
            t(no(js("v9.01", "null", go + "v9.01/MeshLink.exe")) && no(js("v9.01", sha, "https://github.com/Inconnu/MeshLink.exe")) && no("[]"), "sans empreinte ou autre depot : refuse");
            t(Updater.HasPc, "interface PC integree");
            w(bad == 0 ? "TOUT EST BON" : bad + " ECHEC(S)"); if (bad > 0) throw new Exception("essais en échec");
        }
    }
}
