// MeshLink - (c) 2026 F5PBG - GPL v3
// Recherche des appareils par leur identifiant USB ; aucun autre port serie n'est ouvert.
using System;
using System.Collections.Generic;
using System.IO.Ports;
using System.Linq;
using Microsoft.Win32;

namespace MeshLink
{
    /// <summary>Pendant une operation, MeshLink PC (dossier app) et le telephone liberent l'appareil : un seul programme a la fois peut s'y connecter.</summary>
    public sealed class Turn : IDisposable
    {
        readonly System.Threading.Mutex m = new System.Threading.Mutex(false, @"Local\MeshLinkReglage");
        public Turn() { if (PcOpen) System.Threading.Thread.Sleep(1500); }
        /// <summary>MeshLink PC est ouvert.</summary>
        public static bool PcOpen { get { System.Threading.Mutex pc; if (!System.Threading.Mutex.TryOpenExisting(@"Local\MeshLinkPC", out pc)) return false; pc.Dispose(); return true; } }
        public void Dispose() { Lan.Release(); m.Dispose(); }
    }
    public static class Devices
    {
        static List<string> Ports(string id)
        {
            var r = new List<string>();
            var here = new HashSet<string>(SerialPort.GetPortNames(), StringComparer.OrdinalIgnoreCase);
            using (var k = Registry.LocalMachine.OpenSubKey(@"SYSTEM\CurrentControlSet\Enum\USB"))
                foreach (var d in k == null ? new string[0] : k.GetSubKeyNames().Where(x => x.StartsWith(id, StringComparison.OrdinalIgnoreCase)))
                    using (var i = k.OpenSubKey(d))
                        foreach (var s in i.GetSubKeyNames())
                            using (var p = i.OpenSubKey(s + @"\Device Parameters"))
                            {
                                var n = p == null ? null : p.GetValue("PortName") as string;
                                if (n != null && here.Contains(n) && !r.Contains(n)) r.Add(n);
                            }
            return r;
        }
        public static List<string> Screens() { return Ports("VID_1A86&PID_7523"); }
        public static List<string> Gateways() { return Ports("VID_239A&PID_8029"); }
        /// <summary>Port USB de la passerelle, sinon son adresse sur le reseau.</summary>
        public static string Gateway() { return Gateways().FirstOrDefault() ?? Lan.Gateway; }
        public static bool IsScreen(string port) { return Screens().Contains(port); }
        /// <summary>Le second processeur de l'ecran est vu : l'ecran est bien branche, meme sans pilote CH340.</summary>
        public static bool ScreenPlugged() { return Buzzers().Count > 0; }
        /// <summary>Second processeur de l'écran, qui commande le buzzer.</summary>
        public static List<string> Buzzers() { return Ports("VID_2886&PID_0050"); }
    }
}
