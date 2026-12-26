// MeshLink - (c) 2026 F5PBG - GPL v3
// Recherche de la passerelle sur le reseau local (port 4403 de Meshtastic), quand elle n'est pas branchee en USB.
using System;
using System.Collections.Generic;
using System.Linq;
using System.Net;
using System.Net.NetworkInformation;
using System.Net.Sockets;
using System.Threading;

namespace MeshLink
{
    public static class Lan
    {
        const int Port = 4403;
        const ulong Rak4631 = 9;
        static volatile string found; static readonly object one = new object();
        /// <summary>Adresse de la passerelle trouvee, ou null.</summary>
        public static string Gateway { get { return found; } }
        public static bool Is(string port) { IPAddress a; return port != null && port.Contains(".") && IPAddress.TryParse(port, out a); }
        public static TcpClient Open(string address, int ms)
        {
            var c = new TcpClient { NoDelay = true, SendTimeout = 3000 };
            try
            {
                var r = c.BeginConnect(address, Port, null, null);
                if (!r.AsyncWaitHandle.WaitOne(ms)) throw new Exception("pas de réponse à l'adresse " + address);
                c.EndConnect(r);
                // La passerelle attend chaque accuse de reception avant la trame suivante ; Windows les retarde de 200 ms : 21 s au lieu de 2
                try { c.Client.IOControl(unchecked((int)0x98000017), BitConverter.GetBytes(1), null); } catch (SocketException) { }
                return c;
            }
            catch { c.Close(); throw; }
        }
        // Les 254 adresses voisines du PC, sur ses seules cartes reliees a un reseau prive
        static List<string> Neighbours()
        {
            var l = new List<string>(); var mine = new HashSet<string>();
            foreach (var n in NetworkInterface.GetAllNetworkInterfaces().Where(x => x.OperationalStatus == OperationalStatus.Up && x.NetworkInterfaceType != NetworkInterfaceType.Loopback))
            {
                var p = n.GetIPProperties(); if (!p.GatewayAddresses.Any(g => g.Address.AddressFamily == AddressFamily.InterNetwork)) continue;
                foreach (var a in p.UnicastAddresses.Where(x => x.Address.AddressFamily == AddressFamily.InterNetwork))
                {
                    var b = a.Address.GetAddressBytes(); mine.Add(a.Address.ToString());
                    if (!Private(b)) continue;
                    for (int i = 1; i < 255; i++) l.Add(b[0] + "." + b[1] + "." + b[2] + "." + i);
                }
            }
            return l.Distinct().Where(x => !mine.Contains(x)).ToList();
        }
        public static bool Private(byte[] b) { return b[0] == 10 || b[0] == 192 && b[1] == 168 || b[0] == 172 && b[1] >= 16 && b[1] < 32; }
        static List<string> Listening()
        {
            var tries = new List<KeyValuePair<string, TcpClient>>();
            foreach (var a in Neighbours())
            {
                var c = new TcpClient();
                try { c.BeginConnect(a, Port, r => { try { c.EndConnect(r); } catch { } }, null); tries.Add(new KeyValuePair<string, TcpClient>(a, c)); } catch (SocketException) { c.Close(); }
            }
            Thread.Sleep(1500);
            var l = new List<string>();
            foreach (var t in tries) { try { if (t.Value.Client != null && t.Value.Connected) l.Add(t.Key); } catch { } t.Value.Close(); }
            return l;
        }
        /// <summary>Cherche une passerelle RAK4631 ; un autre appareil Meshtastic, comme l'ecran en Wi-Fi, est laisse de cote.</summary>
        public static string Search()
        {
            lock (one)
            {
                string r = null;
                // MeshLink PC vient peut-etre de s'y relier : la passerelle refuse alors toute autre liaison, jusqu'a 21 s
                for (int turn = 0; r == null && turn < (Turn.PcOpen ? 4 : 1); turn++)
                {
                    if (turn > 0) Thread.Sleep(3500);
                    foreach (var a in Listening())
                    {
                        for (int i = 0; i < 2 && r == null; i++)
                        {
                            Thread.Sleep(500);
                            try { using (var l = new Link(a)) { if (!l.Open(12, true)) continue; if (l.Hardware == Rak4631) r = a; break; } } catch (Exception e) { Log.Write("Réseau : " + e.Message); }
                        }
                        if (r != null) break;
                    }
                }
                found = r; Log.Write(r == null ? "Aucune passerelle trouvée sur le réseau" : "Passerelle trouvée sur le réseau"); return r;
            }
        }
    }
}
