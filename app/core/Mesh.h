// MeshLink - (c) 2026 F5PBG - GPL v3
// Liaison avec un appareil Meshtastic : reseau local (port 4403) ou port serie (Windows).
// Sur le reseau, l'appareil n'accepte qu'un programme. Le telephone se relie toujours directement, sans dependre de personne, et prete
// sa liaison (port 4404) : MeshLink PC, ou un second telephone, passe alors par lui. Telephone ferme : le PC se relie directement.
#pragma once
#include <atomic>
#include <functional>
#include <map>
#include <mutex>
#include <stdint.h>
#include <string>
#include <thread>
#include <vector>
class RadioFace;
struct Wire;

class Mesh
{
  public:
    enum State { Searching, Connecting, Connected, Paused, Nothing, Taken, Away };
    std::atomic<int> state{Searching};
    std::atomic<bool> serial{false}, paused{false}; // paused : PC, appareil laisse a un autre programme ; telephone, application fermee
    std::atomic<bool> relayed{false};               // passe par le telephone qui tient l'appareil
    std::atomic<bool> queued{false};                // Taken : attend que le telephone, qui ne prete pas sa liaison, libere l'appareil
    std::atomic<bool> hold{false};                  // reglage de l'appareil en cours (Setup.cpp) : la liaison lui est laissee
    std::atomic<bool> yield{false};                 // telephone : un ordinateur regle l'appareil, qui lui est laisse
    std::atomic<bool> share{false};                 // telephone : prete sa liaison, sinon fait attendre l'ordinateur
    bool phone = false;                             // telephone : prend l'appareil sans chercher personne ; le PC cherche d'abord un telephone deja relie
    uint32_t courtesy = 120000;                     // place laissee a un autre programme, en ms (reduit pour les essais)
    int door = 4404;                                // port de la liaison pretee
    uint32_t here = 0;                              // essais : adresse 127.0.x.x de ce programme, qui ne sort alors pas de cet ordinateur
    std::string address, lender;                    // dernieres adresses de l'appareil et du telephone qui prete sa liaison
    std::function<void(const char *)> log;
    std::function<void(const std::string &)> found, met; // adresses a retenir : l'appareil, le telephone

    void start(void);
    void stop(void);
    void restart(void) { again = true; }
    bool running(void) const { return worker.joinable(); }
    std::vector<std::string> scan(int port, int ms = 1500); // appareils du reseau local qui ecoutent, sans ce telephone ou ce PC
    int borrow(Wire &x, int ms); // relie x au telephone qui tient l'appareil : 1 il prete sa liaison, 2 il ne la prete pas, 0 aucun telephone ; ms : duree de la recherche, 0 pour sa seule derniere adresse
    void setBlue(RadioFace *f, int on); // tache graphique
    void poll(RadioFace *f); // depuis la tache graphique : applique ce qui est arrive
    bool sendText(bool direct, uint32_t node, uint8_t ch, const char *text);
    void setPlace(int32_t lat, int32_t lon, uint32_t now);
    uint32_t me = 0;                 // tache graphique
    std::string version;             // idem
    int radio = 0, internet = 0;     // paquets recus
    int blue = -1;                   // Bluetooth de l'appareil : 0 coupe, 1 en marche, -1 inconnu (idem)
    int fixed = 0;                   // l'appareil garde une position fixe (idem) ; 0 aussi tant qu'on ne sait pas
    struct Text { uint32_t from, to, time; uint8_t ch; std::string text; bool mine; };
    std::function<bool(const Text &, bool)> onText; // vrai en second : message redit par le telephone ; rend faux s'il est deja connu

  private:
    struct Io;
    std::thread worker, server;
    std::atomic<bool> quit{false}, again{false};
    std::mutex gate, out;
    std::vector<std::function<void(RadioFace *)>> todo;
    Io *io = nullptr;
    uint32_t hw = 0;                 // tache de lecture
    std::atomic<uint32_t> mine{0}, hops{3}, turn{0}; // turn : liaisons etablies
    bool complete = false;
    std::vector<uint32_t> seen;      // numeros des derniers paquets
    std::map<std::string, uint32_t> strangers; // muets sur le port 4404, a laisser tranquilles jusqu'a cette heure : autres programmes, ou telephone endormi
    std::vector<std::pair<uint32_t, bool>> waiting; // envois sans reponse, prive ou non (tache graphique)
    void post(std::function<void(RadioFace *)> f) { std::lock_guard<std::mutex> l(gate); todo.push_back(std::move(f)); }
    void run(void);
    bool session(Io &x, bool any);
    void handle(const std::string &m);
    void packet(const std::string &p);
    bool send(const std::string &m);
    std::string search(void);
    int knock(Wire &x, const std::string &a);
    bool stranger(const std::string &a);
    bool rest(void); // laisser l'appareil a un autre
    void wait(int ms);
    bool once(uint32_t id); // faux : paquet deja vu
    // Liaison pretee : seulement ce qu'il faut a l'autre, jamais les mots de passe ni les cles
    std::mutex shelf;
    std::vector<std::string> kept;           // trames de presentation
    std::map<uint32_t, std::string> stations;
    std::vector<std::string> fresh;          // a transmettre aux autres
    std::vector<std::string> texts;          // derniers messages, pour celui qui arrive ensuite
    void keep(const std::string &m);
    void written(uint32_t to, uint8_t ch, const std::string &data, uint32_t id); // message ecrit ici : les autres le montrent aussi
    void lend(void);
    void fromGuest(const std::string &m);
};
