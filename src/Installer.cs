// MeshLink - (c) 2026 F5PBG - GPL v3
// Pilote, telechargements verifies par empreinte SHA-256, ecriture du firmware.
using System;
using System.Diagnostics;
using System.IO;
using System.IO.Compression;
using System.IO.Ports;
using System.Linq;
using System.Net;
using System.Reflection;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;

namespace MeshLink
{
    public static class Log
    {
        public static readonly string Dir = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "MeshLink");
        public static string FilePath = Path.Combine(Dir, "journal.txt"); // ailleurs pendant les essais (/faux)
        public static event Action<string> Line;
        public static void Write(string s)
        {
            s = DateTime.Now.ToString("yyyy-MM-dd HH:mm:ss  ") + s;
            try
            {
                Directory.CreateDirectory(Dir);
                if (File.Exists(FilePath) && new FileInfo(FilePath).Length > 500000) File.Delete(FilePath);
                File.AppendAllText(FilePath, s + "\r\n", Encoding.UTF8);
            }
            catch { }
            var l = Line; if (l != null) l(s.Substring(11));
        }
    }

    public class Installer
    {
        public Action<string, int> Progress = (s, p) => { }; // texte, pourcentage (-1 = inconnu)
        const string EspUrl = "https://github.com/espressif/esptool/releases/download/v5.7.0/esptool-v5.7.0-windows-amd64.zip";
        const string EspSha = "c97911246149141eab535b3a6dd5367cd3c16ba17098bce27ac6af780708c9e9";
        const string DrvUrl = "https://catalog.s.download.windowsupdate.com/c/msdownload/update/driver/drvs/2024/12/d148221c-a849-4521-adab-75fe4eeaae9f_a88ef9d328c06688d2addaac6e1a501465c88326.cab";
        const string DrvSha = "e0ad5d1fbca18e20b3a7a6befacabdc7238c95a6adbffa53e1b24614f2674929";
        public const string Release = "https://github.com/F5pbgLudovic/MeshLink/releases/download/v" + MainForm.Version + "/";

        public static string Sha(string file)
        {
            using (var s = File.OpenRead(file)) using (var h = SHA256.Create())
                return BitConverter.ToString(h.ComputeHash(s)).Replace("-", "").ToLowerInvariant();
        }
        /// <summary>Fichier verifie : a cote du programme, deja telecharge, ou pris sur Internet.</summary>
        string Get(string name, string url, string sha, string what)
        {
            foreach (var d in new[] { Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "firmware"), Log.Dir })
            {
                var p = Path.Combine(d, name);
                if (File.Exists(p) && Sha(p) == sha) return p;
            }
            Directory.CreateDirectory(Log.Dir);
            string to = Path.Combine(Log.Dir, name), tmp = to + ".part";
            Download(url, tmp, what, Progress);
            if (Sha(tmp) != sha) { File.Delete(tmp); throw new Exception("Le fichier téléchargé n'est pas celui attendu (" + what + "). Rien n'a été installé."); }
            if (File.Exists(to)) File.Delete(to);
            File.Move(tmp, to);
            return to;
        }
        public static void Download(string url, string tmp, string what, Action<string, int> progress)
        {
            Log.Write("Téléchargement : " + what);
            ServicePointManager.SecurityProtocol |= SecurityProtocolType.Tls12;
            var q = (HttpWebRequest)WebRequest.Create(url);
            q.UserAgent = "MeshLink/" + MainForm.Version; q.Timeout = 30000; q.ReadWriteTimeout = 30000;
            using (var r = q.GetResponse()) using (var i = r.GetResponseStream()) using (var o = File.Create(tmp))
            {
                var b = new byte[81920]; long t = 0; int n;
                while ((n = i.Read(b, 0, b.Length)) > 0)
                {
                    o.Write(b, 0, n); t += n;
                    progress("Téléchargement : " + what, r.ContentLength > 0 ? (int)(t * 100 / r.ContentLength) : -1);
                }
            }
        }
        static int Run(string exe, string args, Action<string> line, int seconds)
        {
            var p = new Process { StartInfo = new ProcessStartInfo(exe, args) { UseShellExecute = false, CreateNoWindow = true, RedirectStandardOutput = true, RedirectStandardError = true, StandardOutputEncoding = Encoding.UTF8 } };
            p.OutputDataReceived += (s, e) => { if (e.Data != null) line(e.Data); };
            p.ErrorDataReceived += (s, e) => { if (e.Data != null) line(e.Data); };
            p.Start(); p.BeginOutputReadLine(); p.BeginErrorReadLine();
            if (!p.WaitForExit(seconds * 1000)) { try { p.Kill(); } catch { } throw new TimeoutException("L'opération a dépassé le temps prévu."); }
            p.WaitForExit();
            return p.ExitCode;
        }
        public void Driver()
        {
            var cab = Get("ch341.cab", DrvUrl, DrvSha, "pilote USB CH340 (catalogue Microsoft)");
            var dir = Path.Combine(Log.Dir, "ch341"); Directory.CreateDirectory(dir);
            var sys = Environment.GetFolderPath(Environment.SpecialFolder.System);
            if (Run(Path.Combine(sys, "expand.exe"), "-F:* \"" + cab + "\" \"" + dir + "\"", s => { }, 60) != 0) throw new Exception("Le pilote n'a pas pu être décompressé.");
            var inf = Directory.GetFiles(dir, "*.inf", SearchOption.AllDirectories).First();
            Progress("Installation du pilote : acceptez la demande de Windows", -1);
            Process p;
            try { p = Process.Start(new ProcessStartInfo(Path.Combine(sys, "pnputil.exe"), "/add-driver \"" + inf + "\" /install") { UseShellExecute = true, Verb = "runas", WindowStyle = ProcessWindowStyle.Hidden }); }
            catch (System.ComponentModel.Win32Exception) { throw new Exception("L'installation du pilote a été refusée."); }
            p.WaitForExit(120000);
            Log.Write("pnputil : code " + p.ExitCode); // 259 = deja a jour, 3010 = redemarrage conseille
            if (p.ExitCode != 0 && p.ExitCode != 259 && p.ExitCode != 3010) throw new Exception("Windows n'a pas installé le pilote (code " + p.ExitCode + ").");
        }
        string EspTool()
        {
            var exe = Path.Combine(Log.Dir, @"esptool-5.7.0\esptool.exe");
            if (File.Exists(exe)) return exe;
            var zip = Get("esptool-5.7.0.zip", EspUrl, EspSha, "outil d'écriture Espressif");
            Directory.CreateDirectory(Path.GetDirectoryName(exe));
            using (var z = ZipFile.OpenRead(zip)) z.Entries.First(e => e.Name == "esptool.exe").ExtractToFile(exe, true);
            File.Delete(zip);
            return exe;
        }
        void Esp(string port, int baud, string args, string what, int seconds)
        {
            var exe = EspTool(); var last = "";
            Log.Write(what);
            int code = Run(exe, "--chip esp32s3 --port " + port + " --baud " + baud + " " + args, s =>
            {
                var m = Regex.Match(s, @"(\d+(?:\.\d+)?)\s?%");
                if (m.Success) Progress(what, (int)double.Parse(m.Groups[1].Value, System.Globalization.CultureInfo.InvariantCulture));
                else if (s.Trim() != "" && !s.StartsWith("MAC")) last = s.Trim();
            }, seconds);
            if (code != 0) { Log.Write("esptool : " + last); throw new Exception("Échec : " + what + ". Débranchez puis rebranchez l'écran et recommencez."); }
        }
        // Liste "nom empreinte" integree au programme par build.ps1
        static string ShaOf(string name)
        {
            using (var s = Assembly.GetExecutingAssembly().GetManifestResourceStream("firmware.txt"))
                if (s != null) using (var r = new StreamReader(s))
                        foreach (var l in r.ReadToEnd().Split('\n').Select(x => x.Trim().Split(' ')).Where(x => x.Length == 2))
                            if (l[0] == name) return l[1];
            throw new Exception("Firmware absent de cette version de MeshLink.");
        }
        public const string FullBin = "MeshLink-ecran-1.00-complet.bin", UpdateBin = "MeshLink-ecran-1.00-mise-a-jour.bin", OtaBin = "MeshLink-ecran-1.00-ota.bin", FsBin = "MeshLink-ecran-1.00-fichiers.bin", BuzzerUf2 = "MeshLink-ecran-1.00-buzzer.uf2";
        /// <summary>L'écran a reçu une interface MeshLink différente de celle de cette version.</summary>
        public static bool ScreenLate { get { var h = Memo.Get("ecran"); try { return h != "" && h != ShaOf(UpdateBin); } catch (Exception) { return false; } } }
        string Fw(string n) { return Get(n, Release + n, ShaOf(n), n); }
        /// <summary>Envoie une lettre au second processeur et rend ce qu'il ecrit pendant ce temps.</summary>
        public static string AskBuzzer(string port, string letter, int ms, string until)
        {
            using (var s = new SerialPort(port, 115200) { DtrEnable = true, RtsEnable = true, WriteTimeout = 2000 })
            {
                s.Open(); Thread.Sleep(100); s.DiscardInBuffer(); s.Write(letter);
                var b = new StringBuilder(); var end = DateTime.UtcNow.AddMilliseconds(ms);
                while (DateTime.UtcNow < end) { b.Append(s.ReadExisting()); int i = b.ToString().IndexOf(until, StringComparison.Ordinal); if (i >= 0 && b.ToString().IndexOf('\n', i) > 0) break; Thread.Sleep(20); }
                return b.ToString();
            }
        }
        public static bool BuzzerReady(string port) { try { return AskBuzzer(port, "v", 4000, "MeshLink 1.00").Contains("MeshLink 1.00"); } catch (Exception e) { Log.Write("Buzzer : " + e.Message); return false; } }
        static string[] Boots() { return DriveInfo.GetDrives().Where(d => { try { return d.IsReady && d.VolumeLabel == "RPI-RP2" && File.ReadAllText(Path.Combine(d.Name, "INFO_UF2.TXT")).Contains("RPI-RP2"); } catch { return false; } }).Select(d => d.Name).ToArray(); }
        /// <summary>Programme du buzzer : le second processeur redemarre en lecteur USB, on y copie le fichier.</summary>
        public void Buzzer(string file = null)
        {
            var l = Devices.Buzzers(); if (l.Count != 1) throw new Exception("Buzzer : il faut un seul écran branché.");
            var uf2 = file ?? Fw(BuzzerUf2);
            if (Boots().Length > 0) throw new Exception("Un autre lecteur RPI-RP2 est branché. Débranchez-le et recommencez.");
            Progress("Programme du buzzer", -1); Log.Write("Écriture du programme du buzzer");
            try // le port disparait pendant l'appel : c'est le but
            {
                using (var s = new SerialPort(l[0], 1200) { DtrEnable = true }) { s.Open(); GC.SuppressFinalize(s.BaseStream); Thread.Sleep(200); s.DtrEnable = false; Thread.Sleep(100); }
            }
            catch (IOException) { }
            string[] d = Boots(); for (int i = 0; i < 60 && d.Length == 0; i++) { Thread.Sleep(500); d = Boots(); }
            if (d.Length != 1) throw new Exception("Le second processeur n'est pas passé en mode mise à jour. Débranchez puis rebranchez l'écran et recommencez.");
            try { File.Copy(uf2, Path.Combine(d[0], "buzzer.uf2")); } catch (IOException) { } // il redemarre des la derniere ecriture
            for (int i = 0; i < 60 && Devices.Buzzers().Count == 0; i++) Thread.Sleep(500);
            if (Devices.Buzzers().Count == 0) throw new Exception("Le second processeur n'est pas revenu. Débranchez puis rebranchez l'écran.");
            Thread.Sleep(3000);
        }
        public void Backup(string port, string file)
        {
            Esp(port, 115200, "read-flash 0 0x800000 \"" + file + "\"", "Sauvegarde de l'écran", 1500);
        }
        public void Restore(string port, string file)
        {
            Esp(port, 460800, "write-flash 0x0 \"" + file + "\"", "Restauration de l'écran", 600); Memo.Set("ecran", "");
        }
        public void Update(string port)
        {
            var a = Fw(UpdateBin);
            Esp(port, 460800, "write-flash 0x10000 \"" + a + "\"", "Écriture de l'écran", 400); Memo.Set("ecran", ShaOf(UpdateBin));
        }
        public void Full(string port)
        {
            string a = Fw(FullBin), b = Fw(OtaBin), c = Fw(FsBin); // tout est la avant d'effacer
            Esp(port, 460800, "erase-flash", "Effacement de l'écran", 120);
            Thread.Sleep(1000);
            Esp(port, 460800, "write-flash 0x0 \"" + a + "\" 0x5D0000 \"" + b + "\" 0x670000 \"" + c + "\"", "Écriture de l'écran", 500); Memo.Set("ecran", ShaOf(UpdateBin));
        }
    }
}
