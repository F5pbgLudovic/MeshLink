// MeshLink V1.00 - (c) 2026 F5PBG - GPL v3
// Mise a jour par la derniere version publiee sur GitHub, et application MeshLink PC integree a ce programme.
using System;
using System.Collections;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Net;
using System.Reflection;
using System.Text;
using System.Threading;
using System.Web.Script.Serialization;

namespace MeshLink
{
    /// <summary>Choix gardes d'une ouverture a l'autre ; aucun compte ni mot de passe.</summary>
    public static class Memo
    {
        static readonly string file = Path.Combine(Log.Dir, "choix.txt");
        static Dictionary<string, string> Read() { try { return File.ReadAllLines(file).Select(x => x.Split(new[] { '=' }, 2)).Where(x => x.Length == 2).GroupBy(x => x[0]).ToDictionary(x => x.Key, x => x.Last()[1]); } catch (IOException) { return new Dictionary<string, string>(); } }
        public static string Get(string k) { string v; return Read().TryGetValue(k, out v) ? v : ""; }
        public static void Set(string k, string v) { var d = Read(); d[k] = v; try { Directory.CreateDirectory(Log.Dir); File.WriteAllLines(file, d.Select(x => x.Key + "=" + x.Value)); } catch (IOException e) { Log.Write("Choix non gardé : " + e.Message); } }
    }
    public class Found { public string Version, Url, Sha; }
    public static class Updater
    {
        public const string Page = "https://github.com/F5pbgLudovic/MeshLink/releases/latest", Apk = Page + "/download/PhoneMeshLink.apk";
        const string Api = "https://api.github.com/repos/F5pbgLudovic/MeshLink/releases/latest", Files = "https://github.com/F5pbgLudovic/MeshLink/releases/download/";
        static string server; // essais
        public static string Server { set { if (value != null && value.StartsWith("http://127.0.0.1:")) server = value; } }
        static string Me { get { return System.Windows.Forms.Application.ExecutablePath; } }

        public static bool Newer(string a, string b)
        {
            var x = a.Split('.'); var y = b.Split('.');
            for (int i = 0; i < Math.Max(x.Length, y.Length); i++) { int p = 0, q = 0; if (i < x.Length) int.TryParse(x[i], out p); if (i < y.Length) int.TryParse(y[i], out q); if (p != q) return p > q; }
            return false;
        }
        /// <summary>Lit la reponse de GitHub ; null si cette version n'est pas plus recente.</summary>
        public static Found Parse(string json, string name, string files)
        {
            var j = new JavaScriptSerializer { MaxJsonLength = 4000000 }.DeserializeObject(json) as Dictionary<string, object>;
            Func<Dictionary<string, object>, string, string> s = (d, k) => { object v; return d.TryGetValue(k, out v) ? v as string ?? "" : ""; };
            object list; if (j == null || !j.TryGetValue("assets", out list)) throw new Exception("Réponse de GitHub illisible.");
            var tag = s(j, "tag_name").TrimStart('v', 'V'); if (!Newer(tag, MainForm.Version)) return null;
            var a = ((IEnumerable)list).OfType<Dictionary<string, object>>().FirstOrDefault(x => s(x, "name") == name); string h = a == null ? "" : s(a, "digest"), u = a == null ? "" : s(a, "browser_download_url");
            if (h.Length != 71 || !h.StartsWith("sha256:") || !u.StartsWith(files) || !u.EndsWith("/" + name)) throw new Exception("La version " + tag + " existe, mais son fichier ne peut pas être vérifié.");
            return new Found { Version = tag, Url = u, Sha = h.Substring(7).ToLowerInvariant() };
        }
        /// <summary>Version plus recente, ou null si celle-ci est la derniere.</summary>
        public static Found Look()
        {
            ServicePointManager.SecurityProtocol |= SecurityProtocolType.Tls12;
            var q = (HttpWebRequest)WebRequest.Create(server ?? Api); q.UserAgent = "MeshLink/" + MainForm.Version; q.Accept = "application/vnd.github+json"; q.Timeout = q.ReadWriteTimeout = 15000;
            try { using (var r = q.GetResponse()) using (var t = new StreamReader(r.GetResponseStream(), Encoding.UTF8)) return Parse(t.ReadToEnd(), "MeshLink.exe", server == null ? Files : "http://127.0.0.1:"); }
            catch (WebException e) { var r = e.Response as HttpWebResponse; if (r != null && r.StatusCode == HttpStatusCode.NotFound) throw new Exception("Aucune version n'est publiée pour l'instant."); throw new Exception("GitHub ne répond pas. Vérifiez l'accès à Internet."); }
        }
        /// <summary>Remplace ce programme ; la nouvelle version s'ouvre au prochain lancement.</summary>
        public static void Install(Found f, Action<string, int> progress)
        {
            string next = Me + ".nouveau", old = Me + ".ancien";
            try { File.Create(next).Dispose(); } catch (Exception) { throw new Exception("La version " + f.Version + " est disponible, mais ce dossier est protégé. Téléchargez-la sur la page de MeshLink."); }
            try
            {
                Installer.Download(f.Url, next, "MeshLink " + f.Version, progress);
                if (Installer.Sha(next) != f.Sha) throw new Exception("Le fichier reçu n'est pas conforme. Rien n'a été installé.");
                if (File.Exists(old)) File.Delete(old);
                File.Move(Me, old); // Windows permet de renommer un programme ouvert
                try { File.Move(next, Me); } catch { File.Move(old, Me); throw; }
                Log.Write("Version " + f.Version + " en place");
            }
            finally { if (File.Exists(next)) File.Delete(next); }
        }
        public static void Clean() { for (int i = 0; i < 10; i++) try { File.Delete(Me + ".ancien"); return; } catch (Exception) { Thread.Sleep(500); } }

        // ---------------------------------------------------------------- MeshLink PC
        public static bool HasPc { get { return Assembly.GetExecutingAssembly().GetManifestResourceInfo("MeshLinkPC.exe") != null; } }
        /// <summary>Met l'application a sa place habituelle si elle manque ou si celle-ci est plus recente, puis l'ouvre.</summary>
        public static string OpenPc(bool open = true)
        {
            var to = Path.Combine(Log.Dir, "MeshLinkPC.exe"); byte[] b;
            using (var s = Assembly.GetExecutingAssembly().GetManifestResourceStream("MeshLinkPC.exe")) { if (s == null) throw new Exception("Cette version de MeshLink ne contient pas l'interface."); b = new byte[s.Length]; for (int n = 0; n < b.Length; ) n += s.Read(b, n, b.Length - n); }
            bool put = !File.Exists(to);
            if (!put) { var v = FileVersionInfo.GetVersionInfo(to).FileVersion ?? "0"; put = !Newer(v, MainForm.Version) && !File.ReadAllBytes(to).SequenceEqual(b); } // elle se met aussi a jour seule : ne pas revenir en arriere
            if (put)
            {
                Directory.CreateDirectory(Log.Dir); string next = to + ".nouveau", old = to + ".ancien"; File.WriteAllBytes(next, b);
                if (File.Exists(old)) try { File.Delete(old); } catch (Exception) { old += Environment.TickCount; }
                if (File.Exists(to)) File.Move(to, old);
                File.Move(next, to); Log.Write("Interface MeshLink PC installée");
            }
            if (open) Process.Start(new ProcessStartInfo(to) { UseShellExecute = true, WorkingDirectory = Log.Dir });
            return put ? "Interface installée et ouverte." : "Interface ouverte.";
        }
    }
}
