// MeshLink - (c) 2026 F5PBG - GPL v3
// Liaison avec un appareil Meshtastic : reseau local (port 4403) ou port serie (Windows).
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

class Mesh
{
  public:
    enum State { Searching, Connecting, Connected, Paused, Nothing, Taken, Away };
    std::atomic<int> state{Searching};
    std::atomic<bool> serial{false}, paused{false}; // paused : laisse l'appareil a un autre programme de ce PC
    std::atomic<bool> relayed{false};               // telephone : passe par le PC
    std::atomic<bool> hold{false};                  // reglage de l'appareil en cours (Setup.cpp) : la liaison lui est laissee
    std::atomic<uint32_t> yield{0};                 // PC : un telephone regle l'appareil jusqu'a cet instant
    std::atomic<bool> share{false};                 // PC : prete sa liaison au telephone (port 4404)
    uint32_t courtesy = 120000;                     // place laissee a un autre programme, en ms (reduit pour les essais)
    int door = 4404;                                // port de la liaison pretee ; un autre pour les essais, qui ne sortent alors pas de cet ordinateur
    bool here = false;                              // essais : partage limite a cet ordinateur
    bool seek = false;                              // telephone : prefere la liaison pretee par le PC
    std::string address;                            // derniere adresse trouvee, essayee d'abord
    std::function<void(const char *)> log;
    std::function<void(const std::string &)> found; // adresse a retenir

    void start(void);
    void stop(void);
    void restart(void) { again = true; }
    bool running(void) const { return worker.joinable(); }
    std::vector<std::string> scan(int port, bool alone = false); // appareils du reseau local qui ecoutent, sans ce telephone ou ce PC
    void poll(RadioFace *f); // depuis la tache graphique : applique ce qui est arrive
    bool sendText(bool direct, uint32_t node, uint8_t ch, const char *text);
    void setPlace(int32_t lat, int32_t lon, uint32_t now);
    uint32_t me = 0;                 // tache graphique
    std::string version;             // idem
    int radio = 0, internet = 0;     // paquets recus
    struct Text { uint32_t from, to, time; uint8_t ch; std::string text; bool mine; };
    std::function<void(const Text &)> onText;

  private:
    struct Io;
    std::thread worker, lender;
    std::atomic<bool> quit{false}, again{false};
    std::mutex gate, out;
    std::vector<std::function<void(RadioFace *)>> todo;
    Io *io = nullptr;
    uint32_t mine = 0, hw = 0;       // tache de lecture
    std::atomic<uint32_t> hops{3};
    bool complete = false;
    std::vector<uint32_t> seen;
    std::vector<std::pair<uint32_t, bool>> waiting; // envois sans reponse, prive ou non (tache graphique)
    void post(std::function<void(RadioFace *)> f) { std::lock_guard<std::mutex> l(gate); todo.push_back(std::move(f)); }
    void run(void);
    bool session(Io &x, bool any);
    void handle(const std::string &m);
    void packet(const std::string &p);
    bool send(const std::string &m);
    std::string search(int port);
    bool rest(void); // laisser l'appareil a un autre
    void wait(int ms);
    // Liaison pretee : seulement ce qu'il faut au telephone, jamais les mots de passe ni les cles
    std::mutex shelf;
    std::vector<std::string> kept;           // trames de presentation
    std::map<uint32_t, std::string> stations;
    std::vector<std::string> fresh;          // a transmettre aux telephones
    void keep(const std::string &m);
    void lend(void);
    void fromPhone(const std::string &m);
};
