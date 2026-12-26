// MeshLink V1.00 - (c) 2026 F5PBG - GPL v3
// Lecture et ecriture generiques des messages protobuf : les champs inconnus sont conserves tels quels,
// un reglage que MeshLink ne connait pas n'est donc jamais perdu.
using System;
using System.Collections.Generic;
using System.IO;
using System.Text;

namespace MeshLink
{
    public class PB
    {
        class Field { public int Num, Wire; public ulong Val; public byte[] Data; }
        readonly List<Field> f = new List<Field>();

        public static PB Parse(byte[] d)
        {
            var m = new PB(); int p = 0;
            while (p < d.Length)
            {
                ulong k = Var(d, ref p);
                var x = new Field { Num = (int)(k >> 3), Wire = (int)(k & 7) };
                if (x.Wire == 0) x.Val = Var(d, ref p);
                else if (x.Wire == 5) { Need(d, p, 4); x.Val = BitConverter.ToUInt32(d, p); p += 4; }
                else if (x.Wire == 1) { Need(d, p, 8); x.Val = BitConverter.ToUInt64(d, p); p += 8; }
                else if (x.Wire == 2)
                {
                    ulong n = Var(d, ref p);
                    if (n > (ulong)(d.Length - p)) throw new InvalidDataException("message tronque");
                    x.Data = new byte[n]; Array.Copy(d, p, x.Data, 0, (int)n); p += (int)n;
                }
                else throw new InvalidDataException("champ inconnu");
                m.f.Add(x);
            }
            return m;
        }
        static void Need(byte[] d, int p, int n) { if (p + n > d.Length) throw new InvalidDataException("message tronque"); }
        static ulong Var(byte[] d, ref int p)
        {
            ulong v = 0; int s = 0;
            while (true)
            {
                Need(d, p, 1);
                byte b = d[p++];
                v |= (ulong)(b & 127) << s;
                if (b < 128) return v;
                if ((s += 7) > 63) throw new InvalidDataException("nombre trop long");
            }
        }
        static void PutVar(Stream o, ulong v) { while (v > 127) { o.WriteByte((byte)(v | 128)); v >>= 7; } o.WriteByte((byte)v); }
        public byte[] Bytes()
        {
            var o = new MemoryStream();
            foreach (var x in f)
            {
                PutVar(o, (ulong)(x.Num << 3 | x.Wire));
                if (x.Wire == 0) PutVar(o, x.Val);
                else if (x.Wire == 5) o.Write(BitConverter.GetBytes((uint)x.Val), 0, 4);
                else if (x.Wire == 1) o.Write(BitConverter.GetBytes(x.Val), 0, 8);
                else { PutVar(o, (ulong)x.Data.Length); o.Write(x.Data, 0, x.Data.Length); }
            }
            return o.ToArray();
        }
        Field Find(int n) { for (int i = f.Count - 1; i >= 0; i--) if (f[i].Num == n) return f[i]; return null; }
        public bool Has(int n) { return Find(n) != null; }
        public PB Clear(int n) { f.RemoveAll(x => x.Num == n); return this; }
        PB Put(int n, int wire, ulong v, byte[] d)
        {
            int i = f.FindIndex(x => x.Num == n);
            Clear(n);
            f.Insert(i < 0 ? f.Count : i, new Field { Num = n, Wire = wire, Val = v, Data = d });
            return this;
        }
        public ulong U(int n) { var x = Find(n); return x == null ? 0 : x.Val; }
        public bool B(int n) { return U(n) != 0; }
        public float F(int n) { return BitConverter.ToSingle(BitConverter.GetBytes((uint)U(n)), 0); }
        public byte[] D(int n) { var x = Find(n); return x == null || x.Data == null ? new byte[0] : x.Data; }
        public string S(int n) { return Encoding.UTF8.GetString(D(n)); }
        public PB M(int n) { return Parse(D(n)); }
        // Valeur nulle = champ absent, comme le veut proto3
        public PB Set(int n, ulong v) { return v == 0 ? Clear(n) : Put(n, 0, v, null); }
        public PB Set(int n, bool v) { return Set(n, v ? 1UL : 0UL); }
        public PB SetFix(int n, uint v) { return Put(n, 5, v, null); }
        public PB SetF(int n, float v) { return v == 0 ? Clear(n) : Put(n, 5, BitConverter.ToUInt32(BitConverter.GetBytes(v), 0), null); }
        public PB Set(int n, byte[] v) { return Put(n, 2, 0, v); }
        public PB Set(int n, string v) { return string.IsNullOrEmpty(v) ? Clear(n) : Set(n, Encoding.UTF8.GetBytes(v)); }
        public PB Set(int n, PB v) { return Set(n, v.Bytes()); }
    }
}
