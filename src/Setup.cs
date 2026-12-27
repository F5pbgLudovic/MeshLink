// MeshLink - (c) 2026 F5PBG - GPL v3
// Reglages des deux appareils : ecriture, relecture et comparaison.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;

namespace MeshLink
{
    public class Settings
    {
        public string Call = "", ShortScreen = "", ShortGateway = "", MqttUser = "", MqttPass = "", Ssid = "", WifiPass = "";
        public bool Gaulix = true; public double Lat, Lon;
        public int GatewayPlace; // position de la passerelle : 0 fixe, 1 GPS branche dessus, 2 recue d'une application

        public static bool ParsePlace(string s, out double lat, out double lon)
        {
            lat = lon = 0; s = (s ?? "").Trim();
            if (Regex.IsMatch(s, "^[A-Ra-r]{2}[0-9]{2}([A-Xa-x]{2})?$"))
            {
                s = s.ToUpperInvariant();
                lon = (s[0] - 'A') * 20 - 180 + (s[2] - '0') * 2; lat = (s[1] - 'A') * 10 - 90 + (s[3] - '0');
                if (s.Length == 6) { lon += (s[4] - 'A' + .5) / 12; lat += (s[5] - 'A' + .5) / 24; } else { lon += 1; lat += .5; }
                return true;
            }
            var m = Regex.Match(s, @"^(-?\d{1,2}(?:[.,]\d+)?)\s*[;, ]\s*(-?\d{1,3}(?:[.,]\d+)?)$");
            if (!m.Success) return false;
            lat = double.Parse(m.Groups[1].Value.Replace(',', '.'), CultureInfo.InvariantCulture);
            lon = double.Parse(m.Groups[2].Value.Replace(',', '.'), CultureInfo.InvariantCulture);
            return Math.Abs(lat) <= 90 && Math.Abs(lon) <= 180;
        }
        static int Len(string s) { return Encoding.UTF8.GetByteCount(s); }
        public string Check(bool screen, bool gateway)
        {
            if (Call.Length == 0 || Len(Call) > 39) return "Saisissez votre indicatif ou votre nom (39 caractères au plus).";
            if (screen && (ShortScreen.Length == 0 || Len(ShortScreen) > 4)) return "Le nom court de l'écran doit faire 1 à 4 caractères.";
            if (gateway && (ShortGateway.Length == 0 || Len(ShortGateway) > 4)) return "Le nom court de la passerelle doit faire 1 à 4 caractères.";
            if (Len(MqttUser) > 63 || Len(MqttPass) > 31) return "Compte Gaulix : 63 caractères au plus pour l'identifiant, 31 pour le mot de passe.";
            if (Gaulix && (MqttUser == "") != (MqttPass == "")) return "Compte Gaulix : remplissez l'identifiant et le mot de passe, ou laissez les deux vides.";
            if (Len(Ssid) > 32 || Len(WifiPass) > 64) return "Wi-Fi : nom de 32 caractères au plus, mot de passe de 64 au plus.";
            return null;
        }
    }

    public static class Setup
    {
        static readonly string[] GaulixChannels = { "Fr_Balise", "Fr_EMCOM", "Fr_BlaBla" };

        static PB Cfg(Link l, int n) { PB c; return l.Config.TryGetValue(n, out c) ? PB.Parse(c.Bytes()) : new PB(); }
        static PB Mod(Link l, int n) { PB c; return l.Module.TryGetValue(n, out c) ? PB.Parse(c.Bytes()) : new PB(); }

        // Canal Gaulix reste dans l'appareil alors que le reseau choisi ne s'en sert pas
        static bool Leftover(Link l, int i) { return l.Channels[i] != null && l.Channels[i].U(3) != 0 && l.Channels[i].M(2).S(3).StartsWith("Fr_"); }
        /// <summary>Source de la position : 0 fixe, 1 GPS, 2 application (par Ethernet, Bluetooth ou USB).</summary>
        public static PB Position(PB c, int source) { return c.Set(1, 43200UL).Set(3, source == 0).Set(13, source == 1 ? 1UL : 2UL); }
        public static int Source(PB c) { return c.B(3) ? 0 : c.U(13) == 1 ? 1 : 2; }
        // Etat voulu, construit a partir de l'etat lu : tout ce qui n'est pas cite ici est conserve.
        static List<KeyValuePair<string, PB>> Wanted(Link l, Settings s, bool gateway)
        {
            var r = new List<KeyValuePair<string, PB>>();
            Action<string, int, PB> add = (n, k, m) => r.Add(new KeyValuePair<string, PB>(n, new PB().Set(k, m)));
            var o = new PB().Set(2, s.Call).Set(3, gateway ? s.ShortGateway : s.ShortScreen);
            if (l.Owner.B(6)) o.Set(6, true);
            add("nom", 32, o);
            var lora = Cfg(l, 6).Set(1, true).Set(2, s.Gaulix ? 7UL : 0UL).Set(7, 3UL).Set(8, 3UL).Set(9, true).Set(10, 27UL).Set(11, 0UL).Set(13, true)
                .SetF(14, s.Gaulix ? 869.4625f : 0f).Set(104, false).Set(105, true);
            add("radio", 34, new PB().Set(6, lora));
            add("appareil", 34, new PB().Set(1, Cfg(l, 1).Set(1, 0UL).Set(11, "CET-1CEST,M3.5.0,M10.5.0/3")));
            add("position", 34, new PB().Set(2, Position(Cfg(l, 2), gateway ? s.GatewayPlace : 0)));
            var net = Cfg(l, 4);
            if (gateway) net.Set(6, true);
            else if (s.Ssid != "") net.Set(1, true).Set(3, s.Ssid).Set(4, s.WifiPass);
            if (gateway || s.Ssid != "") add("réseau", 34, new PB().Set(4, net));
            for (int i = 0; i < 8; i++)
            {
                var c = new PB().Set(1, (ulong)i);
                string name = s.Gaulix && i < GaulixChannels.Length ? GaulixChannels[i] : "";
                if (i == 0 || name != "")
                    c.Set(2, new PB().Set(2, new byte[] { 1 }).Set(3, name).Set(5, true).Set(6, true).Set(7, new PB().Set(1, i == 0 ? 13UL : 0UL))).Set(3, i == 0 ? 1UL : 2UL);
                else if (!Leftover(l, i)) continue; // canal ajoute par l'utilisateur, ou vide : on n'y touche pas
                add("canal " + i, 33, c);
            }
            if (gateway)
            {
                var q = Mod(l, 1).Set(1, true).Set(2, s.Gaulix ? "mqtt.gaulix.fr" : "mqtt.meshtastic.org").Set(5, !s.Gaulix).Set(7, false).Set(8, "msh/EU_868").Set(9, false)
                    .Set(10, true).Set(11, new PB().Set(1, 3600UL).Set(2, 13UL).Set(3, true));
                if (!s.Gaulix) q.Set(3, "meshdev").Set(4, "large4cats"); // compte public, publie par Meshtastic
                else if (s.MqttUser != "") q.Set(3, s.MqttUser).Set(4, s.MqttPass);
                add("Internet", 35, new PB().Set(1, q));
            }
            else
            {
                var u = PB.Parse(l.Ui.Bytes()).Set(1, 1UL).Set(11, 1UL);
                if (u.U(2) < 10) u.Set(2, 153UL);
                if (u.U(3) < 300 && u.U(3) != 0) u.Set(3, 300UL);
                add("affichage", 46, u);
            }
            return r;
        }
        // Compare avec ce que l'appareil a vraiment enregistre
        static List<string> Differences(Link l, Settings s, bool gateway)
        {
            var bad = new List<string>(); var lora = Cfg(l, 6);
            Action<bool, string> need = (ok, n) => { if (!ok) bad.Add(n); };
            need(l.Owner.S(2) == s.Call && l.Owner.S(3) == (gateway ? s.ShortGateway : s.ShortScreen), "nom");
            need(lora.U(2) == (s.Gaulix ? 7UL : 0UL) && lora.U(7) == 3 && lora.B(9) && !lora.B(104) && Math.Abs(lora.F(14) - (s.Gaulix ? 869.4625f : 0f)) < .001, "radio");
            need(Source(Cfg(l, 2)) == (gateway ? s.GatewayPlace : 0), "position");
            for (int i = 0; i < 8; i++)
            {
                var c = l.Channels[i] ?? new PB(); if (i > 0 && !(s.Gaulix && i < 3) && !Leftover(l, i)) continue;
                string name = s.Gaulix && i < 3 ? GaulixChannels[i] : "";
                need(c.U(3) == (i == 0 ? 1UL : name != "" ? 2UL : 0UL) && (c.U(3) == 0 || c.M(2).S(3) == name && c.M(2).B(5) && c.M(2).B(6)), "canal " + i);
            }
            var q = Mod(l, 1);
            if (gateway) need(Cfg(l, 4).B(6) && q.B(1) && q.S(2) == (s.Gaulix ? "mqtt.gaulix.fr" : "mqtt.meshtastic.org") && q.B(5) != s.Gaulix && (!s.Gaulix || s.MqttUser == "" || q.S(3) == s.MqttUser && q.S(4) == s.MqttPass), "Internet");
            else if (s.Ssid != "") need(Cfg(l, 4).B(1) && Cfg(l, 4).S(3) == s.Ssid, "Wi-Fi");
            return bad;
        }
        /// <summary>Réglages actuels de la passerelle, sans le compte (il reste dans l'appareil).</summary>
        public static Settings Current(Link l)
        {
            return new Settings { Call = l.Owner.S(2), ShortGateway = l.Owner.S(3), Gaulix = Mod(l, 1).S(2) == "mqtt.gaulix.fr", GatewayPlace = Source(Cfg(l, 2)), Lat = (int)(uint)l.OwnPosition.U(1) / 1e7, Lon = (int)(uint)l.OwnPosition.U(2) / 1e7 };
        }
        /// <summary>Noms des réglages que Apply changerait ; jamais leur contenu.</summary>
        public static List<string> Changes(Link l, Settings s, bool gateway)
        {
            var r = Differences(l, s, gateway);
            foreach (var x in Wanted(l, s, gateway))
                for (int k = 1; k < 20; k++)
                {
                    var m = x.Value.M(34).Has(k) ? x.Value.M(34).M(k) : x.Value.M(35).Has(k) ? x.Value.M(35).M(k) : null; if (m == null) continue;
                    PB c; (x.Value.Has(34) ? l.Config : l.Module).TryGetValue(k, out c);
                    if ((c == null || !c.Bytes().SequenceEqual(m.Bytes())) && !r.Contains(x.Key)) r.Add(x.Key);
                }
            return r;
        }
        public static PB TimeNow() { return new PB().SetFix(43, (uint)(DateTime.UtcNow - new DateTime(1970, 1, 1)).TotalSeconds); }

        /// <summary>Ouvre l'appareil, en attendant qu'il ait fini de redemarrer.</summary>
        public static Link Connect(Func<string> port, int seconds, bool settingsOnly = false, uint who = 0)
        {
            var end = DateTime.UtcNow.AddSeconds(seconds); string err = "appareil introuvable"; int miss = 0, other = 0;
            do
            {
                var p = port();
                if (p != null)
                {
                    Link l = null;
                    try { l = new Link(p); if (l.Open(12, settingsOnly) && l.Me != 0 && (who == 0 || l.Me == who)) return l; bool wrong = l.Me != 0 && who != 0; err = wrong ? "un autre appareil répond à sa place" : "l'appareil ne répond pas en Meshtastic"; if (wrong && ++other == 3) end = DateTime.MinValue; } // inutile d'insister
                    catch (UnauthorizedAccessException) { err = "le port " + p + " est occupé par un autre programme"; }
                    catch (Exception e) { err = e.Message; }
                    if (l != null) l.Dispose();
                    if (Lan.Is(p) && !p.StartsWith("127.") && ++miss % 4 == 0) Lan.Search(); // son adresse a pu changer en redemarrant ; 127 : appareil d'essai, sur cet ordinateur
                }
                Thread.Sleep(1000);
            } while (DateTime.UtcNow < end);
            throw new Exception("Connexion impossible : " + err + ".");
        }
        public static void Apply(Func<string> port, Settings s, bool gateway, Action<string, int> progress)
        {
            string who = gateway ? "Passerelle" : "Écran";
            uint me = 0; int cuts = 0; // celui du premier tour, et aucun autre
            for (int turn = 1; ; turn++)
            {
                bool denied = false;
                progress(who + " : lecture", -1);
                using (var l = Connect(port, 60, true, me))
                {
                    me = l.Me;
                    Log.Write(who + " : Meshtastic " + l.Version + ", réglage en cours");
                    var w = Wanted(l, s, gateway); int i = 0;
                    try
                    {
                        l.Admin(TimeNow(), false, 2);
                        l.Admin(new PB().Set(64, true), false, 3);
                        foreach (var x in w)
                        {
                            progress(who + " : " + x.Key, i++ * 100 / w.Count);
                            if (x.Key == "Internet") denied |= !l.Order(x.Value, 20); // la passerelle essaie d'abord ce serveur et ce compte
                            else l.Admin(x.Value, false, 3);
                        }
                        if (!gateway || s.GatewayPlace == 0) l.Admin(new PB().Set(41, new PB().SetFix(1, unchecked((uint)(int)Math.Round(s.Lat * 1e7))).SetFix(2, unchecked((uint)(int)Math.Round(s.Lon * 1e7))).Set(5, 1UL)), false, 3);
                        l.Admin(new PB().Set(65, true), false, 5);
                    }
                    catch (Exception) // un telephone qui s'ouvre prend la passerelle : il est prie de la laisser (Lan.Ask), et tout est renvoye
                    {
                        if (!l.Lost || ++cuts > 4) throw;
                        Log.Write(who + " : liaison prise par un autre programme, réglages renvoyés"); turn--; continue;
                    }
                }
                progress(who + " : redémarrage", -1);
                Thread.Sleep(9000);
                using (var l = Connect(port, 90, true, me))
                {
                    l.Admin(TimeNow(), false, 2);
                    var d = Differences(l, s, gateway);
                    if (d.Count == 0) { Log.Write(who + " : réglages enregistrés et relus, tout est conforme"); return; }
                    Log.Write(who + " : à refaire : " + string.Join(", ", d));
                    if (denied && d.Count == 1) throw new Exception("La passerelle n'a pas pu se relier au serveur Internet " + (s.Gaulix ? "avec ce compte Gaulix. Vérifiez l'identifiant et le mot de passe" : "de Meshtastic") + ". Le reste est enregistré.");
                    if (turn == 3) throw new Exception(who + " : réglages non conservés (" + string.Join(", ", d) + ").");
                }
            }
        }
    }
}
