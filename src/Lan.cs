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
        // Le telephone MeshLink se relie toujours directement a la passerelle, qui n'accepte qu'un programme. Il la laisse a ce PC, sans qu'ils se
        // la disputent, tant que cette liaison (port 4404) reste ouverte. Trames : 102 = il se presente (1 il prete sa liaison, 2 non), 100 = demande, 101 = reponse (1 oui, 2 non)
        static readonly byte[] Hello = { 0x94, 0xC3, 0, 3, 0xB0, 6, 1 }, Busy = { 0x94, 0xC3, 0, 3, 0xB0, 6, 2 }, Please = { 0x94, 0xC3, 0, 4, 0xA0, 6, 0xAC, 2 }, Yes = { 0x94, 0xC3, 0, 3, 0xA8, 6, 1 }, No = { 0x94, 0xC3, 0, 3, 0xA8, 6, 2 };
        static readonly HashSet<string> strangers = new HashSet<string>(); // autres programmes sur ce port, a ne plus deranger
        static TcpClient phone; static DateTime looked; static bool again;
        /// <summary>Demande au telephone, s'il tient la passerelle, de la laisser jusqu'a Release.</summary>
        static void Ask(string gateway)
        {
            if (phone != null)
            {
                try { var b = new byte[512]; while (phone.Available > 0) phone.GetStream().Read(b, 0, b.Length); if (!phone.Client.Poll(0, SelectMode.SelectRead) || phone.Available > 0) return; } catch (Exception) { }
                Drop(); // application fermee, ou telephone parti
            }
            if ((DateTime.UtcNow - looked).TotalSeconds < 3) return;
            bool test = gateway.StartsWith("127."); // passerelle d'essai : le telephone aussi est alors sur ce PC
            var all = test ? Enumerable.Range(1, 3).Select(i => gateway.Substring(0, gateway.LastIndexOf('.') + 1) + i).ToList() : Neighbours();
            foreach (var a in Listening(all.Where(x => !strangers.Contains(x)), test ? 4414 : 4404, again ? 1000 : 2500, true))
            {
                var c = new TcpClient { NoDelay = true, SendTimeout = 3000, ReceiveTimeout = 500 };
                try
                {
                    var r = c.BeginConnect(a, test ? 4414 : 4404, null, null); if (!r.AsyncWaitHandle.WaitOne(2500)) throw new TimeoutException(); c.EndConnect(r);
                    if (Hear(c, 3, Hello, Busy) < 0) { strangers.Add(a); c.Close(); continue; }
                    c.GetStream().Write(Please, 0, Please.Length); int said = Hear(c, 5, Yes, No);
                    if (said == 0) { phone = c; Log.Write("Le téléphone laisse la passerelle à ce PC"); Thread.Sleep(300); return; }
                    c.Close(); if (said == 1) throw new InvalidOperationException("le téléphone règle la passerelle en ce moment");
                }
                catch (InvalidOperationException) { throw; }
                catch (Exception e) { c.Close(); Log.Write("Téléphone : " + e.Message); }
            }
            looked = DateTime.UtcNow; again = true;
        }
        // Rang de la premiere de ces trames qui arrive, ou -1
        static int Hear(TcpClient c, int seconds, params byte[][] wanted)
        {
            var got = new List<byte>(); var b = new byte[512];
            for (var end = DateTime.UtcNow.AddSeconds(seconds); DateTime.UtcNow < end;)
            {
                int n = 0; try { n = c.GetStream().Read(b, 0, b.Length); if (n == 0) return -1; } catch (System.IO.IOException e) { var s = e.InnerException as SocketException; if (s == null || s.SocketErrorCode != SocketError.TimedOut) return -1; }
                got.AddRange(b.Take(n)); var t = BitConverter.ToString(got.ToArray());
                for (int i = 0; i < wanted.Length; i++) if (t.Contains(BitConverter.ToString(wanted[i]))) return i;
            }
            return -1;
        }
        static void Drop() { if (phone != null) phone.Close(); phone = null; looked = DateTime.MinValue; }
        /// <summary>Fin des operations : le telephone reprend la passerelle.</summary>
        public static void Release() { Drop(); again = false; }
        public static TcpClient Open(string address, int ms)
        {
            Ask(address);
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
        // Adresses qui ecoutent sur ce port ; first : la premiere suffit
        static List<string> Listening(IEnumerable<string> all, int port, int ms, bool first)
        {
            var tries = new List<KeyValuePair<string, TcpClient>>(); var l = new List<string>();
            foreach (var a in all)
            {
                var c = new TcpClient();
                try { c.BeginConnect(a, port, r => { try { c.EndConnect(r); } catch { } }, null); tries.Add(new KeyValuePair<string, TcpClient>(a, c)); } catch (SocketException) { c.Close(); }
            }
            for (var end = DateTime.UtcNow.AddMilliseconds(ms); DateTime.UtcNow < end && !(first && l.Count > 0);)
            {
                Thread.Sleep(50);
                foreach (var t in tries) try { if (t.Value.Client != null && t.Value.Connected && !l.Contains(t.Key)) l.Add(t.Key); } catch { }
            }
            foreach (var t in tries) t.Value.Close();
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
                    foreach (var a in Listening(Neighbours(), Port, 1500, false))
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
