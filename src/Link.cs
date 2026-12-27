// MeshLink - (c) 2026 F5PBG - GPL v3
// Dialogue avec un appareil Meshtastic par le port serie ou par le reseau (memes trames 0x94 0xC3 longueur).
using System;
using System.Collections.Generic;
using System.IO.Ports;
using System.Linq;
using System.Net.Sockets;
using System.Threading;

namespace MeshLink
{
    public class Node { public uint Num; public string Name = "", Short = ""; public bool Mqtt; public DateTime Heard; }

    public class Link : IDisposable
    {
        readonly Func<byte[], int> read; readonly Action<byte[]> write; readonly Action close; volatile bool lost;
        readonly object gate = new object();
        readonly AutoResetEvent wake = new AutoResetEvent(false);
        Thread reader; volatile bool stop;
        readonly Random rnd = new Random();
        uint nonce; volatile bool complete; DateTime news; // derniere trame de la lecture en cours
        readonly Dictionary<uint, PB> answers = new Dictionary<uint, PB>();

        public uint Me;
        public string Env = "", Version = "";
        public ulong Hardware;
        public PB Owner = new PB(), Ui = new PB(), OwnPosition = new PB();
        public Dictionary<int, PB> Config = new Dictionary<int, PB>(), Module = new Dictionary<int, PB>();
        public PB[] Channels = new PB[8];
        public Dictionary<uint, Node> Nodes = new Dictionary<uint, Node>();
        public int RadioPackets, MqttPackets; public bool Rebooted;
        public event Action<uint, bool, PB> Packet; // origine, par Internet, contenu en clair

        /// <summary>L'appareil a ferme cette liaison : il redemarre, ou un autre programme l'a prise.</summary>
        public bool Lost { get { return lost; } }

        public Link(string port)
        {
            if (Lan.Is(port))
            {
                var c = Lan.Open(port, 4000); var io = c.GetStream();
                read = b => { int n = io.Read(b, 0, b.Length); if (n == 0) throw new System.IO.EndOfStreamException(); return n; };
                write = b => io.Write(b, 0, b.Length); close = c.Close;
            }
            else
            {
                var sp = new SerialPort(port, 115200) { DtrEnable = true, RtsEnable = false, ReadTimeout = 500, WriteTimeout = 3000, ReadBufferSize = 65536 };
                // CH340 : DTR et RTS au meme niveau pour ne pas redemarrer l'ESP32
                if (Devices.IsScreen(port)) { sp.DtrEnable = false; sp.RtsEnable = false; }
                sp.Open();
                read = b => sp.Read(b, 0, b.Length); write = b => sp.Write(b, 0, b.Length); close = sp.Close;
            }
            reader = new Thread(ReadLoop) { IsBackground = true, Name = "lecture " + port };
            reader.Start();
        }
        void ReadLoop()
        {
            var one = new byte[4096]; var b = new List<byte>();
            while (!stop)
            {
                int n;
                try { n = read(one); }
                catch (TimeoutException) { continue; }
                catch { lost = true; wake.Set(); break; }
                for (int i = 0; i < n; i++) b.Add(one[i]);
                while (true)
                {
                    int s = 0;
                    while (s < b.Count && b[s] != 0x94) s++;
                    if (s > 0) b.RemoveRange(0, s); // texte de service : ignore, il peut contenir des secrets
                    if (b.Count < 4) break;
                    int len = b[2] << 8 | b[3];
                    if (b[1] != 0xC3 || len > 512) { b.RemoveAt(0); continue; }
                    if (b.Count < 4 + len) break;
                    var d = b.GetRange(4, len).ToArray();
                    b.RemoveRange(0, 4 + len);
                    try { lock (gate) Handle(PB.Parse(d)); } catch (Exception e) { Log.Write("trame ignoree : " + e.GetType().Name); }
                    wake.Set();
                }
            }
        }
        static int First(PB m, int max) { for (int i = 1; i <= max; i++) if (m.Has(i)) return i; return 0; }
        void Handle(PB r)
        {
            if (!r.Has(2)) news = DateTime.UtcNow;
            if (r.Has(3)) { var i = r.M(3); Me = (uint)i.U(1); Env = i.S(13); }
            else if (r.Has(4))
            {
                var n = r.M(4); var u = n.M(2); uint num = (uint)n.U(1);
                if (num == Me) { Owner = u; OwnPosition = n.M(3); }
                uint h = (uint)n.U(5);
                Nodes[num] = new Node { Num = num, Name = u.S(2), Short = u.S(3), Mqtt = n.B(8), Heard = h == 0 ? DateTime.MinValue : new DateTime(1970, 1, 1).AddSeconds(h) };
            }
            else if (r.Has(5)) { var c = r.M(5); int k = First(c, 16); if (k > 0) Config[k] = c.M(k); }
            else if (r.Has(9)) { var c = r.M(9); int k = First(c, 20); if (k > 0) Module[k] = c.M(k); }
            else if (r.Has(10)) { var c = r.M(10); int k = (int)c.U(1); if (k < 8) Channels[k] = c; }
            else if (r.Has(13)) { var m = r.M(13); Version = m.S(1); Hardware = m.U(9); }
            else if (r.Has(17)) Ui = r.M(17);
            else if (r.Has(7)) { if ((uint)r.U(7) == nonce) complete = true; }
            else if (r.Has(8)) Rebooted = true;
            else if (r.Has(2))
            {
                var p = r.M(2); uint from = (uint)p.U(1); bool mqtt = p.B(14); var d = p.M(4);
                if (d.U(1) == 6 || d.U(1) == 5) { var id = (uint)d.U(6); if (id != 0 && (d.U(1) == 6 || !answers.ContainsKey(id))) answers[id] = d; }
                if (from == Me || from == 0) return;
                if (mqtt) MqttPackets++; else RadioPackets++;
                Node n; if (!Nodes.TryGetValue(from, out n)) Nodes[from] = n = new Node { Num = from };
                n.Mqtt = mqtt; n.Heard = DateTime.UtcNow;
                if (d.U(1) == 4 && d.Has(2)) { var u = d.M(2); n.Name = u.S(2); n.Short = u.S(3); }
                if (Packet != null) Packet(from, mqtt, d);
            }
        }
        void Send(PB m)
        {
            var d = m.Bytes(); var o = new byte[d.Length + 4];
            o[0] = 0x94; o[1] = 0xC3; o[2] = (byte)(d.Length >> 8); o[3] = (byte)d.Length;
            Array.Copy(d, 0, o, 4, d.Length);
            lock (write) write(o);
        }
        /// <summary>Demande tout le contenu de l'appareil, ou seulement ses reglages. Faux si l'appareil ne parle pas Meshtastic.</summary>
        public bool Open(int seconds, bool settingsOnly = false)
        {
            var end = DateTime.UtcNow.AddSeconds(seconds); var limit = DateTime.UtcNow.AddSeconds(60); var next = DateTime.MinValue;
            var wakeUp = new byte[32]; for (int i = 0; i < 32; i++) wakeUp[i] = 0xC3;
            while (true)
            {
                DateTime now = DateTime.UtcNow, fresh; lock (gate) fresh = news;
                if (now > limit || now > end && (now - fresh).TotalSeconds > 4) return false; // par Ethernet, 80 stations prennent 10 s : attendre tant que cela avance
                if (now > next && (now - fresh).TotalSeconds > 8)
                {
                    next = now.AddSeconds(8);
                    lock (gate) { nonce = settingsOnly ? 69420u : (uint)rnd.Next(100000, int.MaxValue); complete = false; }
                    try { lock (write) write(wakeUp); Thread.Sleep(100); Send(new PB().Set(3, (ulong)nonce)); }
                    catch (TimeoutException) { }
                }
                wake.WaitOne(200);
                if (complete) return true;
                if (lost) return false;
            }
        }
        uint SendData(uint to, int port, byte[] payload, bool ask)
        {
            uint id = (uint)rnd.Next(1, int.MaxValue);
            var d = new PB().Set(1, (ulong)port).Set(2, payload).Set(3, ask);
            var p = new PB().SetFix(2, to).Set(4, d).SetFix(6, id).Set(10, port == 6);
            Send(new PB().Set(1, p));
            return id;
        }
        /// <summary>Envoie un ordre d'administration a l'appareil branche et attend sa confirmation.</summary>
        public PB Admin(PB m, bool ask, int seconds = 6)
        {
            uint id = SendData(Me, 6, m.Bytes(), ask);
            var end = DateTime.UtcNow.AddSeconds(seconds);
            while (DateTime.UtcNow < end)
            {
                lock (gate)
                {
                    PB d;
                    if (answers.TryGetValue(id, out d) && (!ask || d.U(1) == 6))
                    {
                        if (d.U(1) == 6) return d.M(2);
                        var routing = d.M(2);
                        if (routing.U(3) != 0) throw new Exception("Réglage refusé par l'appareil (code " + routing.U(3) + ").");
                        return routing;
                    }
                }
                if (lost && ask) throw new Exception("La liaison avec l'appareil est coupée.");
                wake.WaitOne(100);
            }
            if (ask) throw new TimeoutException("L'appareil ne répond pas.");
            return null; // certaines versions ne confirment pas : le resultat est relu ensuite
        }
        /// <summary>Donne un ordre ; faux si l'appareil le refuse. Sans réponse, le résultat est relu ensuite.</summary>
        public bool Order(PB m, int seconds)
        {
            uint id = SendData(Me, 6, m.Bytes(), true);
            var end = DateTime.UtcNow.AddSeconds(seconds);
            while (DateTime.UtcNow < end && !lost)
            {
                lock (gate) { PB d; if (answers.TryGetValue(id, out d)) return d.U(1) != 5 || d.M(2).U(3) < 32; }
                wake.WaitOne(100);
            }
            return true;
        }
        /// <summary>Se presente aux autres stations (nom et cle publique) : necessaire aux messages prives.</summary>
        public void Announce()
        {
            var u = PB.Parse(Owner.Bytes());
            if (Config.ContainsKey(8)) u.Set(8, Config[8].D(1));
            SendData(0xFFFFFFFF, 4, u.Bytes(), false);
        }
        public PB Status() { return Admin(new PB().Set(16, true), true).M(17); }
        public Node[] Snapshot() { lock (gate) return Nodes.Values.ToArray(); }
        public void Dispose()
        {
            stop = true;
            try { Send(new PB().Set(4, true)); } catch { }
            try { close(); } catch { }
            reader.Join(1500);
        }
    }
}
