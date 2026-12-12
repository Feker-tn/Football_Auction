// ============================================================================
// MINI FOOTBALL AUCTION GAME - WEB EDITION (pure C++17, zero JavaScript)
// ============================================================================
#include <iostream>
#include <vector>
#include <string>
#include <map>
#include <memory>
#include <sstream>
#include <algorithm>
#include <random>
#include <stdexcept>
#include <iomanip>
#include <cmath>
#include <cstring>
#include <ctime>
#include <csignal>
#include <tuple>
#include <cstdint>
#include <climits>
#include <mutex>
#include <thread>
#ifndef _WIN32
  #include <netdb.h>
  #include <arpa/inet.h>
#endif
#ifdef _WIN32
  #include <winsock2.h>
  #include <ws2tcpip.h>
  typedef SOCKET sock_t;
  #define CLOSESOCK closesocket
  typedef int ssize_t_;
#else
  #include <sys/socket.h>
  #include <netinet/in.h>
  #include <unistd.h>
  typedef int sock_t;
  #define CLOSESOCK close
  typedef ssize_t ssize_t_;
#endif

using namespace std;

class FootballGameException : public runtime_error {
public:
    explicit FootballGameException(const string& message) : runtime_error(message) {}
};

class Footballer {
protected:
    int id;
    string name;
    string position;
    int rating;
    string tier;

public:
    Footballer() : id(0), name("Unknown"), position("ST"), rating(50), tier("Mid") {}

    Footballer(int id, const string& name, const string& position, int rating, const string& tier = "Normal")
        : id(id), name(name), position(position), rating(rating), tier(tier) {
        if (rating < 1 || rating > 99) throw FootballGameException("Rating must be between 1 and 99.");
    }

    Footballer(const Footballer& other)
        : id(other.id), name(other.name), position(other.position), rating(other.rating), tier(other.tier) {}

    virtual ~Footballer() {}

    virtual Footballer* clone() const { return new Footballer(*this); }

    int getId() const { return id; }
    string getName() const { return name; }
    string getPosition() const { return position; }
    int getRating() const { return rating; }
    string getTier() const { return tier; }

    void setName(const string& n) { name = n; }
    void setPosition(const string& p) { position = p; }
    void setRating(int r) {
        if (r < 1 || r > 99) throw FootballGameException("Invalid rating! Must be 1-99.");
        rating = r;
    }
    void setTier(const string& t) { tier = t; }

    virtual double calculateEffectiveScore() const { return static_cast<double>(rating); }
    virtual double auraBonus() const { return 0.0; }

    bool operator==(const Footballer& other) const {
        return (id == other.id || name == other.name);
    }

    friend ostream& operator<<(ostream& os, const Footballer& f) {
        os << "[" << f.position << "] " << f.name << " (" << f.rating << " OVR - " << f.tier << ")";
        return os;
    }
};

class LegendFootballer : public Footballer {
private:
    double legendAuraBonus;

public:
    LegendFootballer(int id, const string& name, const string& position, int rating, double aura = 5.0)
        : Footballer(id, name, position, rating, "Legend"), legendAuraBonus(aura) {}

    LegendFootballer(const LegendFootballer& other)
        : Footballer(other), legendAuraBonus(other.legendAuraBonus) {}

    ~LegendFootballer() override {}

    Footballer* clone() const override { return new LegendFootballer(*this); }

    double getAuraBonus() const { return legendAuraBonus; }
    void setAuraBonus(double b) { legendAuraBonus = b; }

    double calculateEffectiveScore() const override { return rating + legendAuraBonus; }
    double auraBonus() const override { return legendAuraBonus; }
};

class Manager {
private:
    string managerName;
    int budget;
    vector<Footballer*> squad;

public:
    Manager(const string& name = "Player", int initialBudget = 100)
        : managerName(name), budget(initialBudget) {}

    Manager(const Manager& other) : managerName(other.managerName), budget(other.budget) {
        for (const auto* p : other.squad) squad.push_back(p->clone());
    }

    Manager& operator=(const Manager& other) {
        if (this != &other) {
            for (auto* p : squad) delete p;
            squad.clear();
            managerName = other.managerName;
            budget = other.budget;
            for (const auto* p : other.squad) squad.push_back(p->clone());
        }
        return *this;
    }

    ~Manager() { for (auto* p : squad) delete p; }

    string getName() const { return managerName; }
    int getBudget() const { return budget; }
    const vector<Footballer*>& getSquad() const { return squad; }

    void spendBudget(int amount) {
        if (amount > budget) throw FootballGameException("Insufficient budget!");
        budget -= amount;
    }
    void spendBudget(int amount, int discount) { spendBudget(max(0, amount - discount)); }

    const Footballer* findByPosition(const string& pos) const {
        for (const auto* p : squad) if (p->getPosition() == pos) return p;
        return nullptr;
    }
    bool hasPosition(const string& pos) const { return findByPosition(pos) != nullptr; }

    void addPlayerToSquad(const Footballer* player) {
        if (hasPosition(player->getPosition()))
            throw FootballGameException("Position " + player->getPosition() + " is already filled!");
        squad.push_back(player->clone());
    }

    double getTotalTeamScore() const {
        double t = 0.0;
        for (const auto* p : squad) t += p->calculateEffectiveScore();
        return t;
    }
};

struct RenderCtx {
    string navActive;
    int poolCount = 0;
    int refresh = 0;
    string hostHeader;
    string protoHeader;
};

static string esc(const string& s) {
    string o;
    for (char c : s) {
        switch (c) {
            case '&': o += "&amp;"; break;
            case '<': o += "&lt;"; break;
            case '>': o += "&gt;"; break;
            case '"': o += "&quot;"; break;
            case '\'': o += "&#39;"; break;
            default: o += c;
        }
    }
    return o;
}

static string urlDecode(const string& s) {
    string o;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '+') o += ' ';
        else if (s[i] == '%' && i + 2 < s.size() + 0 && isxdigit((unsigned char)s[i + 1]) && isxdigit((unsigned char)s[i + 2])) {
            o += static_cast<char>(stoi(s.substr(i + 1, 2), nullptr, 16));
            i += 2;
        } else o += s[i];
    }
    return o;
}

static string urlEncode(const string& s) {
    ostringstream o;
    for (unsigned char c : s) {
        if (isalnum(c) || c == '-' || c == '_' || c == '.') o << c;
        else o << '%' << uppercase << hex << setw(2) << setfill('0') << (int)c;
    }
    return o.str();
}

static map<string, string> parseUrlEncoded(const string& s) {
    map<string, string> m;
    size_t i = 0;
    while (i <= s.size()) {
        size_t amp = s.find('&', i);
        if (amp == string::npos) amp = s.size();
        string pair = s.substr(i, amp - i);
        if (!pair.empty()) {
            size_t eq = pair.find('=');
            if (eq == string::npos) m[urlDecode(pair)] = "";
            else m[urlDecode(pair.substr(0, eq))] = urlDecode(pair.substr(eq + 1));
        }
        i = amp + 1;
    }
    return m;
}

static string fmt1(double v) {
    ostringstream o;
    o << fixed << setprecision(1) << v;
    return o.str();
}

static string toUpper(string s) { transform(s.begin(), s.end(), s.begin(), ::toupper); return s; }
static string toLower(string s) { transform(s.begin(), s.end(), s.begin(), ::tolower); return s; }

static bool parseInt(const string& s, int& out) {
    try {
        size_t pos;
        int v = stoi(s, &pos);
        if (pos != s.size()) return false;
        out = v;
        return true;
    } catch (...) { return false; }
}

static const char* CSS = R"CSS(
:root{--bg:#070b12;--panel:#0e1627;--card:#0e1627;--line:#1e2a44;--txt:#f1f5f9;--dim:#8494ad;--green:#10b981;--cyan:#22d3ee;--pink:#ff5fa2;--mag:#c084fc;--yellow:#fbbf24;--red:#f87171}
*{box-sizing:border-box}
body{margin:0;background:var(--bg);color:var(--txt);font-family:Inter,system-ui,"Segoe UI",Roboto,sans-serif;line-height:1.45}
header{background:#0b1220;border-bottom:1px solid var(--line);padding:14px 28px;display:flex;align-items:center;gap:16px;flex-wrap:wrap}
.brand{display:flex;align-items:center;gap:12px;text-decoration:none;color:var(--txt);margin-right:auto}
.logo{width:50px;height:50px;border-radius:14px;background:linear-gradient(135deg,#10b981,#0d9488);display:grid;place-items:center;font-size:26px;box-shadow:0 6px 20px rgba(16,185,129,.35)}
.brand h1{margin:0;font-size:22px;font-weight:800;letter-spacing:-.3px}
.brand h1 span{color:var(--green)}
.brand small{display:block;color:var(--dim);font-size:13px}
nav{display:flex;gap:10px;flex-wrap:wrap}
nav a{color:#cbd5e1;text-decoration:none;padding:10px 18px;border-radius:12px;background:#1a2438;font-weight:700;font-size:15px}
nav a:hover{background:#243251}
nav a.on{background:linear-gradient(135deg,#059669,#0d9488);color:#fff;box-shadow:0 4px 14px rgba(5,150,105,.35)}
main{max-width:1180px;margin:0 auto;padding:20px}
h2{margin:8px 0 14px;font-size:24px}
.card{background:var(--panel);border:1px solid var(--line);border-radius:14px;padding:16px;margin:14px 0}
table{width:100%;border-collapse:collapse}
th,td{padding:8px 8px;text-align:left;border-bottom:1px solid var(--line)}
th{color:var(--dim);font-weight:700;font-size:12px;letter-spacing:.5px}
input,select,button{font:inherit;padding:10px 12px;border-radius:10px;border:1px solid var(--line);background:#050914;color:var(--txt)}
button,.btn{background:linear-gradient(135deg,#10b981,#0d9488);color:#04221a;font-weight:800;border:0;cursor:pointer;text-decoration:none;display:inline-block;padding:10px 16px;border-radius:10px}
button.danger,.btn.danger{background:#7f1d1d;color:#fecaca}
button.ghost,.btn.ghost{background:#1a2438;color:var(--txt);border:1px solid var(--line)}
button.small,.btn.small{padding:4px 10px;font-size:12px}
label{display:block;margin:12px 0 5px;color:var(--dim);font-size:13px}
.row{display:flex;gap:10px;flex-wrap:wrap;align-items:end}
.flash{background:#3a1a20;border:1px solid #7f1d1d;color:#fecaca;padding:10px 12px;border-radius:10px;margin:8px 0}
.ok{background:#0b2a22;border:1px solid #065f46;color:#a7f3d0;padding:10px 12px;border-radius:10px;margin:8px 0}
.badge{font-size:11px;font-weight:800;padding:3px 9px;border-radius:8px}
.t-Legend{background:var(--yellow);color:#3a2a00}.t-Good{background:#34d399;color:#04301f}
.t-Normal{background:#60a5fa;color:#06224a}.t-Mid{background:#64748b;color:#f1f5f9}
.muted{color:var(--dim)}
.two{display:grid;grid-template-columns:1fr 1fr;gap:16px;margin:16px 0}

.hud{display:grid;grid-template-columns:1fr auto 1fr;gap:16px;align-items:center;background:var(--panel);border:1px solid var(--line);border-radius:18px;padding:16px}
.mgr{display:flex;justify-content:space-between;align-items:center;gap:12px;background:#050914;border-radius:12px;padding:12px 16px;border:1px solid}
.mgr.m1{border-color:#0e7490}.mgr.m2{border-color:#9d174d}
.mn{font-size:12px;font-weight:800;letter-spacing:1px;text-transform:uppercase}
.m1 .mn{color:var(--cyan)}.m2 .mn{color:var(--pink)}.m2 .mn,.m2 .mb{text-align:right}
.mb{font-size:30px;font-weight:900;line-height:1.1}
.ms{font-size:13px;color:var(--dim);text-align:right}.m2 .ms{text-align:left}
.ms .pw{color:#34d399;font-weight:700}
.mid{text-align:center}
.rpill{display:inline-block;background:#1a2438;border:1px solid #334155;color:var(--yellow);font-weight:800;font-size:13px;letter-spacing:1px;padding:6px 16px;border-radius:999px}
.mpos{font-size:20px;font-weight:800;margin-top:6px}.mpos b{color:#34d399}

.arena{display:grid;grid-template-columns:1fr 1fr 1.25fr;gap:16px;margin:16px 0}
.results{display:grid;grid-template-columns:1fr 1fr;gap:16px;margin:16px auto;max-width:780px}
.rlabel{font-size:13px;font-weight:800;letter-spacing:.5px;margin-bottom:8px}
.rlabel.g{color:#34d399}.rlabel.m{color:var(--mag)}
.pcard{position:relative;border-radius:18px;padding:16px;min-height:330px;display:flex;flex-direction:column;justify-content:space-between;border:1px solid;overflow:hidden}
.pcard .top{display:flex;justify-content:space-between;align-items:center;position:relative;z-index:1}
.chip{font-size:11px;font-weight:800;letter-spacing:.6px;padding:5px 11px;border-radius:8px;background:rgba(5,10,25,.6);color:#fff}
.pcard .rate{font-size:62px;font-weight:900;line-height:1;margin-top:18px;position:relative;z-index:1;text-shadow:0 4px 18px rgba(0,0,0,.35)}
.pcard .rate .star{font-size:26px;color:#fef3c7;margin-left:8px;vertical-align:top}
.pcard .pos{font-weight:800;font-size:14px;opacity:.85;position:relative;z-index:1}
.pcard .foot{border-top:1px solid rgba(255,255,255,.2);padding-top:12px;position:relative;z-index:1}
.pcard .nm{font-size:21px;font-weight:800}
.pcard .sub{font-size:13px;opacity:.85}
.tier-Mid{background:linear-gradient(150deg,#475569,#1e293b);border-color:#64748b}
.tier-Normal{background:linear-gradient(150deg,#1d4ed8,#1e3a8a);border-color:#60a5fa}.tier-Normal .tc{color:#fde68a}
.tier-Good{background:linear-gradient(150deg,#059669,#115e59);border-color:#34d399}.tier-Good .tc{color:#bbf7d0}
.tier-Legend{background:linear-gradient(150deg,#f59e0b,#92400e);border-color:#fde68a;box-shadow:0 0 34px rgba(251,191,36,.35)}.tier-Legend .tc{color:var(--yellow)}
.tier-Legend::after{content:"";position:absolute;inset:0;background:linear-gradient(115deg,transparent 35%,rgba(255,255,255,.22) 50%,transparent 65%)}
.pcard.mystery{background:linear-gradient(150deg,#6b21a8,#3b0764);border:2px dashed #c084fc}
.pcard.mystery .tc{color:#e9d5ff}

.floor{background:var(--panel);border:1px solid var(--line);border-radius:18px;padding:18px;display:flex;flex-direction:column;gap:12px}
.fhead{display:flex;justify-content:space-between;align-items:center;font-size:12px;font-weight:800;letter-spacing:1px;color:var(--dim);border-bottom:1px solid var(--line);padding-bottom:10px}
.live{background:#3b2a0a;color:var(--yellow);border:1px solid #92650f;border-radius:999px;padding:3px 12px;font-size:12px;letter-spacing:0}
.pricebox{background:#050914;border:1px solid var(--line);border-radius:12px;text-align:center;padding:16px}
.pricebox small{display:block;color:var(--dim);letter-spacing:1px;font-size:12px}
.price{font-size:46px;font-weight:900;color:#34d399;line-height:1.15}
.psub{font-size:13px}
.turn{display:flex;justify-content:space-between;font-weight:700}
.c-cyan{color:var(--cyan)}.c-pink{color:var(--pink)}
.floor label{margin:0}
.bidrow{display:grid;grid-template-columns:1fr auto;gap:10px}
.bidrow input{width:100%;font-weight:800;font-size:18px}
.quick{display:grid;grid-template-columns:repeat(3,1fr);gap:10px}
.quick button{background:#1c2740;color:#e2e8f0;border-radius:8px;font-weight:800;padding:9px}
.quick button:hover:not(:disabled){background:#27355a}
.quick button:disabled{opacity:.35;cursor:not-allowed}
.passbtn,button.passbtn{width:100%;background:#2a1520;border:1px solid #7f1d1d;color:#fb7185;font-weight:800;padding:14px;border-radius:10px}
.passbtn:hover{background:#3b1a28}
.floor form{display:flex;flex-direction:column;gap:10px;margin:0}

.lineup{background:var(--panel);border:1px solid var(--line);border-radius:18px;padding:16px}
.lhead{display:flex;justify-content:space-between;align-items:baseline;margin-bottom:10px;font-size:17px}
.pitchbox{background:repeating-linear-gradient(0deg,#0b7a4d 0 46px,#0a7046 46px 92px);border:1px solid #34d39966;border-radius:14px;padding:12px}
.prow{display:grid;gap:8px;margin-bottom:8px}.prow:last-child{margin-bottom:0}
.prow.c1{grid-template-columns:1fr}.prow.c3{grid-template-columns:repeat(3,1fr)}.prow.c4{grid-template-columns:repeat(4,1fr)}
.slot{background:rgba(0,0,0,.28);border:1px solid rgba(255,255,255,.12);border-radius:10px;padding:7px 6px;text-align:center;min-width:0}
.slot .sp{font-size:10px;font-weight:800;color:#6ee7b7;letter-spacing:.6px}
.slot .se{color:rgba(255,255,255,.4);font-size:13px}
.slot .sn{font-size:12px;font-weight:700;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.slot .sr{font-size:16px;font-weight:900;line-height:1.1}
.slot[class*=f-] .sp{color:rgba(255,255,255,.75)}
.f-Mid{background:linear-gradient(150deg,#475569,#1e293b);border-color:#64748b}
.f-Normal{background:linear-gradient(150deg,#1d4ed8,#1e3a8a);border-color:#60a5fa}
.f-Good{background:linear-gradient(150deg,#059669,#115e59);border-color:#34d399}
.f-Legend{background:linear-gradient(150deg,#f59e0b,#92400e);border-color:#fde68a;box-shadow:0 0 14px rgba(251,191,36,.4)}

.bar{display:flex;height:28px;border-radius:8px;overflow:hidden;margin:10px 0}
.bar div{display:flex;align-items:center;justify-content:center;font-size:12px;font-weight:800;color:#04121a}
.winner{text-align:center;font-size:26px;font-weight:900;color:var(--yellow);padding:22px;background:linear-gradient(135deg,#2a1f05,#0e1627)}

@media(max-width:960px){.arena,.hud,.two,.results{grid-template-columns:1fr}.pcard{min-height:260px}}

.menugrid{display:grid;grid-template-columns:1fr 1fr;gap:18px;margin:24px 0}
.bigbtn{display:block;width:100%;text-align:center;padding:28px 18px;border-radius:18px;font-size:21px;font-weight:900;line-height:1.3;cursor:pointer;border:0}
.bigbtn small{display:block;font-weight:600;font-size:13px;margin-top:8px;opacity:.85}
button.bigbtn.join{background:linear-gradient(135deg,#c084fc,#a21caf);color:#fff}
.qrwrap{background:#fff;padding:16px;border-radius:16px;display:inline-block;margin:10px 0}
.roomcode{font-size:38px;font-weight:900;letter-spacing:6px;color:var(--yellow)}
.waiting{text-align:center;padding:28px 20px}
.waiting h3{margin:0 0 6px}
@media(max-width:760px){.menugrid{grid-template-columns:1fr}}
)CSS";

static int gPort = 8080;
static string gLanIp = "127.0.0.1";
static mutex gStateMutex;
static mutex gRngMutex;

static string page(const RenderCtx& ctx, const string& title, const string& body) {
    string refresh = ctx.refresh > 0 ? "<meta http-equiv=\"refresh\" content=\"" + to_string(ctx.refresh) + "\">" : "";
    string nav = string("<nav><a href=\"/play\"") + (ctx.navActive == "play" ? " class=\"on\"" : "") +
                 ">1v1 Arena</a><a href=\"/players\"" + (ctx.navActive == "pool" ? " class=\"on\"" : "") +
                 ">Player Pool (" + to_string(ctx.poolCount) + ")</a>"
                 "<a href=\"/players/search\">Search</a><a href=\"/players/add\">Add Player</a></nav>";
    return "<!doctype html><html lang=\"en\"><head><meta charset=\"utf-8\">"
           "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
           + refresh + "<title>" + esc(title) + "</title><style>" + CSS + "</style></head><body>"
           "<header><a class=\"brand\" href=\"/\"><div class=\"logo\">&#9917;</div><div>"
           "<h1>FOOTBALL <span>AUCTION</span> 1v1</h1><small>4-3-3 Draft &bull; Live Bidding War &bull; Mystery Box</small>"
           "</div></a>" + nav + "</header><main>" + body + "</main></body></html>";
}

static string tierBadge(const string& tier) {
    return "<span class=\"badge t-" + esc(tier) + "\">" + esc(toUpper(tier)) + "</span>";
}

static const vector<string> FORMATION = {"GK", "LB", "CB1", "CB2", "RB", "CM1", "CM2", "CM3", "LW", "ST", "RW"};
static mt19937 gRng(random_device{}() ^ (unsigned)time(nullptr));

template <typename ShuffleFn>
static void safeShuffle(ShuffleFn&& fn) {
    lock_guard<mutex> lk(gRngMutex);
    fn(gRng);
}

static uint32_t safeRandU32() {
    lock_guard<mutex> lk(gRngMutex);
    return gRng();
}

static double safeRollPct() {
    lock_guard<mutex> lk(gRngMutex);
    uniform_real_distribution<double> dist(0.0, 100.0);
    return dist(gRng);
}

class Database {
public:
    vector<Footballer*> players;
    int nextId = 1;

    Database() { seed(); }
    ~Database() { for (auto* p : players) delete p; }
    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    static bool isValidPosition(const string& pos) {
        return find(FORMATION.begin(), FORMATION.end(), pos) != FORMATION.end();
    }

    int countPos(const string& pos) const {
        int c = 0;
        for (auto* p : players) if (p->getPosition() == pos) ++c;
        return c;
    }

    Footballer* byId(int id) const {
        for (auto* p : players) if (p->getId() == id) return p;
        return nullptr;
    }

    void seed() {
        struct SeedData { string pos; vector<tuple<string, int, string>> players; };
        vector<SeedData> d = {
            {"GK", {{"Lev Yashin", 96, "Legend"}, {"Gianluigi Buffon", 94, "Legend"},
                    {"Thibaut Courtois", 90, "Good"}, {"Alisson Becker", 89, "Good"},
                    {"Ederson", 88, "Good"}, {"Mike Maignan", 87, "Normal"},
                    {"Unai Simon", 84, "Normal"}, {"Jordan Pickford", 82, "Normal"},
                    {"Andre Onana", 79, "Mid"}, {"Loris Karius", 74, "Mid"}}},
            {"LB", {{"Roberto Carlos", 95, "Legend"}, {"Paolo Maldini", 96, "Legend"},
                    {"Theo Hernandez", 88, "Good"}, {"Alphonso Davies", 87, "Good"},
                    {"Andy Robertson", 86, "Good"}, {"Ferland Mendy", 84, "Normal"},
                    {"Luke Shaw", 82, "Normal"}, {"Ben Chilwell", 80, "Normal"},
                    {"Marc Cucurella", 78, "Mid"}, {"Layvin Kurzawa", 73, "Mid"}}},
            {"CB1", {{"Franz Beckenbauer", 96, "Legend"}, {"Fabio Cannavaro", 94, "Legend"},
                     {"Virgil van Dijk", 90, "Good"}, {"Ruben Dias", 89, "Good"},
                     {"William Saliba", 87, "Good"}, {"Ronald Araujo", 85, "Normal"},
                     {"Matthijs de Ligt", 84, "Normal"}, {"Fikayo Tomori", 82, "Normal"},
                     {"Harry Maguire", 78, "Mid"}, {"Phil Jones", 72, "Mid"}}},
            {"CB2", {{"Sergio Ramos", 95, "Legend"}, {"Alessandro Nesta", 94, "Legend"},
                     {"Antonio Rudiger", 88, "Good"}, {"Marquinhos", 87, "Good"},
                     {"Eder Militao", 86, "Good"}, {"John Stones", 85, "Normal"},
                     {"Dayot Upamecano", 82, "Normal"}, {"Pau Torres", 81, "Normal"},
                     {"Eric Dier", 77, "Mid"}, {"Shkodran Mustafi", 73, "Mid"}}},
            {"RB", {{"Cafu", 95, "Legend"}, {"Philipp Lahm", 94, "Legend"},
                    {"Kyle Walker", 87, "Good"}, {"Trent Alexander-Arnold", 88, "Good"},
                    {"Achraf Hakimi", 86, "Good"}, {"Dani Carvajal", 85, "Normal"},
                    {"Jules Kounde", 84, "Normal"}, {"Reece James", 82, "Normal"},
                    {"Aaron Wan-Bissaka", 78, "Mid"}, {"Sergino Dest", 74, "Mid"}}},
            {"CM1", {{"Zinedine Zidane", 96, "Legend"}, {"Lothar Matthaus", 94, "Legend"},
                     {"Kevin De Bruyne", 91, "Good"}, {"Jude Bellingham", 90, "Good"},
                     {"Bernardo Silva", 88, "Good"}, {"Nicolo Barella", 86, "Normal"},
                     {"Leon Goretzka", 83, "Normal"}, {"Mateo Kovacic", 82, "Normal"},
                     {"Scott McTominay", 78, "Mid"}, {"Tiemoue Bakayoko", 73, "Mid"}}},
            {"CM2", {{"Xavi Hernandez", 95, "Legend"}, {"Andres Iniesta", 95, "Legend"},
                     {"Rodri", 91, "Good"}, {"Toni Kroos", 89, "Good"},
                     {"Federico Valverde", 88, "Good"}, {"Frenkie de Jong", 86, "Normal"},
                     {"Bruno Guimaraes", 84, "Normal"}, {"Youri Tielemans", 81, "Normal"},
                     {"Fred", 77, "Mid"}, {"Danny Drinkwater", 72, "Mid"}}},
            {"CM3", {{"Andrea Pirlo", 94, "Legend"}, {"Steven Gerrard", 93, "Legend"},
                     {"Luka Modric", 89, "Good"}, {"Martin Odegaard", 88, "Good"},
                     {"Jamal Musiala", 87, "Good"}, {"Pedri", 86, "Normal"},
                     {"Eduardo Camavinga", 84, "Normal"}, {"Adrien Rabiot", 82, "Normal"},
                     {"Ross Barkley", 77, "Mid"}, {"Dele Alli", 74, "Mid"}}},
            {"LW", {{"Ronaldinho", 96, "Legend"}, {"Thierry Henry", 95, "Legend"},
                    {"Vinicius Jr", 90, "Good"}, {"Kylian Mbappe", 91, "Good"},
                    {"Rafael Leao", 87, "Good"}, {"Heung-Min Son", 87, "Normal"},
                    {"Luis Diaz", 84, "Normal"}, {"Jack Grealish", 83, "Normal"},
                    {"Raheem Sterling", 79, "Mid"}, {"Mykhailo Mudryk", 75, "Mid"}}},
            {"ST", {{"Ronaldo Nazario", 97, "Legend"}, {"Pele", 98, "Legend"},
                    {"Erling Haaland", 91, "Good"}, {"Harry Kane", 90, "Good"},
                    {"Robert Lewandowski", 89, "Good"}, {"Victor Osimhen", 87, "Normal"},
                    {"Lautaro Martinez", 86, "Normal"}, {"Alexander Isak", 84, "Normal"},
                    {"Timo Werner", 78, "Mid"}, {"Nicklas Bendtner", 73, "Mid"}}},
            {"RW", {{"Lionel Messi", 98, "Legend"}, {"Garrincha", 95, "Legend"},
                    {"Mohamed Salah", 90, "Good"}, {"Bukayo Saka", 88, "Good"},
                    {"Lamine Yamal", 87, "Good"}, {"Rodrygo", 86, "Normal"},
                    {"Ousmane Dembele", 85, "Normal"}, {"Raphinha", 84, "Normal"},
                    {"Antony", 78, "Mid"}, {"Adama Traore", 75, "Mid"}}}
        };

        vector<SeedData> extra = {
            {"GK", {{"Iker Casillas", 95, "Legend"}, {"Oliver Kahn", 94, "Legend"},
                    {"Peter Schmeichel", 93, "Legend"}, {"Dino Zoff", 93, "Legend"},
                    {"Manuel Neuer", 90, "Good"}, {"Jan Oblak", 89, "Good"},
                    {"Marc-Andre ter Stegen", 88, "Good"}, {"Gianluigi Donnarumma", 88, "Good"},
                    {"Emiliano Martinez", 87, "Good"},
                    {"David Raya", 86, "Normal"}, {"Gregor Kobel", 85, "Normal"},
                    {"Yassine Bounou", 85, "Normal"}, {"Diogo Costa", 85, "Normal"},
                    {"Yann Sommer", 84, "Normal"},
                    {"Hugo Lloris", 79, "Mid"}, {"Kepa Arrizabalaga", 78, "Mid"},
                    {"Robert Sanchez", 75, "Mid"}}},
            {"LB", {{"Giacinto Facchetti", 94, "Legend"}, {"Marcelo", 93, "Legend"},
                    {"Nilton Santos", 93, "Legend"},
                    {"Alex Grimaldo", 87, "Good"}, {"Federico Dimarco", 87, "Good"},
                    {"Nuno Mendes", 86, "Good"}, {"Jordi Alba", 86, "Good"},
                    {"Alejandro Balde", 86, "Good"},
                    {"Lucas Hernandez", 85, "Normal"}, {"Alex Sandro", 83, "Normal"},
                    {"Destiny Udogie", 83, "Normal"}, {"Marcos Acuna", 81, "Normal"},
                    {"Ian Maatsen", 81, "Normal"},
                    {"Sergio Reguilon", 76, "Mid"}, {"Ben Davies", 76, "Mid"},
                    {"Ryan Sessegnon", 74, "Mid"}, {"Junior Firpo", 73, "Mid"}}},
            {"CB1", {{"Franco Baresi", 96, "Legend"}, {"Bobby Moore", 94, "Legend"},
                     {"Carles Puyol", 94, "Legend"},
                     {"Alessandro Bastoni", 88, "Good"}, {"Gabriel Magalhaes", 88, "Good"},
                     {"Josko Gvardiol", 87, "Good"}, {"Kim Min-jae", 86, "Good"},
                     {"Milan Skriniar", 86, "Good"}, {"Pau Cubarsi", 86, "Good"},
                     {"Ibrahima Konate", 86, "Normal"}, {"Nico Schlotterbeck", 84, "Normal"},
                     {"Micky van de Ven", 84, "Normal"}, {"Levi Colwill", 82, "Normal"},
                     {"Evan Ndicka", 82, "Normal"},
                     {"Chris Smalling", 77, "Mid"}, {"Joel Matip", 77, "Mid"},
                     {"Tyrone Mings", 76, "Mid"}}},
            {"CB2", {{"John Terry", 94, "Legend"}, {"Gaetano Scirea", 94, "Legend"},
                     {"Rio Ferdinand", 93, "Legend"},
                     {"Raphael Varane", 88, "Good"}, {"Gleison Bremer", 87, "Good"},
                     {"Jonathan Tah", 87, "Good"}, {"Kalidou Koulibaly", 86, "Good"},
                     {"Mats Hummels", 86, "Good"},
                     {"Marc Guehi", 85, "Normal"}, {"Lisandro Martinez", 84, "Normal"},
                     {"Benjamin Pavard", 83, "Normal"}, {"Wesley Fofana", 82, "Normal"},
                     {"Jarrad Branthwaite", 82, "Normal"}, {"Ezri Konsa", 82, "Normal"},
                     {"Lewis Dunk", 78, "Mid"}, {"Victor Lindelof", 77, "Mid"},
                     {"Jan Vertonghen", 76, "Mid"}}},
            {"RB", {{"Dani Alves", 95, "Legend"}, {"Djalma Santos", 94, "Legend"},
                    {"Javier Zanetti", 93, "Legend"},
                    {"Joao Cancelo", 87, "Good"}, {"Pedro Porro", 86, "Good"},
                    {"Denzel Dumfries", 86, "Good"}, {"Jeremie Frimpong", 86, "Good"},
                    {"Jurrien Timber", 86, "Good"},
                    {"Ben White", 84, "Normal"}, {"Diogo Dalot", 83, "Normal"},
                    {"Noussair Mazraoui", 83, "Normal"}, {"Vanderson", 82, "Normal"},
                    {"Nahuel Molina", 82, "Normal"},
                    {"Kieran Trippier", 79, "Mid"}, {"Ricardo Pereira", 77, "Mid"},
                    {"Serge Aurier", 75, "Mid"}, {"Djed Spence", 73, "Mid"}}},
            {"CM1", {{"Michel Platini", 95, "Legend"}, {"Bobby Charlton", 94, "Legend"},
                     {"Frank Lampard", 93, "Legend"}, {"Patrick Vieira", 93, "Legend"},
                     {"Joshua Kimmich", 89, "Good"}, {"Declan Rice", 88, "Good"},
                     {"Bruno Fernandes", 88, "Good"}, {"Florian Wirtz", 88, "Good"},
                     {"Alexis Mac Allister", 87, "Good"},
                     {"Ilkay Gundogan", 86, "Normal"}, {"Dominik Szoboszlai", 85, "Normal"},
                     {"Sandro Tonali", 84, "Normal"}, {"Teun Koopmeiners", 84, "Normal"},
                     {"Marcel Sabitzer", 82, "Normal"},
                     {"Christian Eriksen", 79, "Mid"}, {"Jorginho", 78, "Mid"},
                     {"Naby Keita", 75, "Mid"}, {"Jesse Lingard", 74, "Mid"}}},
            {"CM2", {{"Zico", 95, "Legend"}, {"Paul Scholes", 94, "Legend"},
                     {"Sergio Busquets", 93, "Legend"}, {"Clarence Seedorf", 93, "Legend"},
                     {"Vitinha", 88, "Good"}, {"Martin Zubimendi", 87, "Good"},
                     {"Aurelien Tchouameni", 87, "Good"}, {"Marco Verratti", 87, "Good"},
                     {"Casemiro", 86, "Good"},
                     {"Moises Caicedo", 85, "Normal"}, {"Joao Neves", 85, "Normal"},
                     {"Ryan Gravenberch", 84, "Normal"}, {"Warren Zaire-Emery", 82, "Normal"},
                     {"Edson Alvarez", 82, "Normal"}, {"Manuel Ugarte", 80, "Normal"},
                     {"Jordan Henderson", 77, "Mid"}, {"James Ward-Prowse", 77, "Mid"},
                     {"Idrissa Gana Gueye", 76, "Mid"}}},
            {"CM3", {{"Diego Maradona", 98, "Legend"}, {"Kaka", 94, "Legend"},
                     {"Ruud Gullit", 94, "Legend"},
                     {"Hakan Calhanoglu", 87, "Good"}, {"Dani Olmo", 87, "Good"},
                     {"Gavi", 86, "Good"}, {"Granit Xhaka", 86, "Good"},
                     {"Mikel Merino", 86, "Good"},
                     {"Julian Brandt", 83, "Normal"}, {"Conor Gallagher", 82, "Normal"},
                     {"Leandro Paredes", 81, "Normal"}, {"Kobbie Mainoo", 80, "Normal"},
                     {"Giovani Lo Celso", 80, "Normal"},
                     {"Mason Mount", 79, "Mid"}, {"Dani Ceballos", 78, "Mid"},
                     {"Philippe Coutinho", 77, "Mid"}, {"Donny van de Beek", 75, "Mid"}}},
            {"LW", {{"Cristiano Ronaldo", 97, "Legend"}, {"George Best", 95, "Legend"},
                    {"Rivaldo", 94, "Legend"}, {"Ryan Giggs", 93, "Legend"},
                    {"Phil Foden", 89, "Good"}, {"Neymar", 88, "Good"},
                    {"Sadio Mane", 87, "Good"}, {"Khvicha Kvaratskhelia", 87, "Good"},
                    {"Leroy Sane", 86, "Good"},
                    {"Kingsley Coman", 85, "Normal"}, {"Jeremy Doku", 84, "Normal"},
                    {"Gabriel Martinelli", 84, "Normal"}, {"Anthony Gordon", 83, "Normal"},
                    {"Alejandro Garnacho", 82, "Normal"},
                    {"Marcus Rashford", 79, "Mid"}, {"Jadon Sancho", 78, "Mid"},
                    {"Wilfried Zaha", 77, "Mid"}}},
            {"ST", {{"Marco van Basten", 96, "Legend"}, {"Gerd Muller", 96, "Legend"},
                    {"Alfredo Di Stefano", 95, "Legend"}, {"Romario", 94, "Legend"},
                    {"Karim Benzema", 89, "Good"}, {"Viktor Gyokeres", 88, "Good"},
                    {"Julian Alvarez", 87, "Good"}, {"Dusan Vlahovic", 86, "Good"},
                    {"Marcus Thuram", 86, "Good"},
                    {"Jonathan David", 84, "Normal"}, {"Ollie Watkins", 84, "Normal"},
                    {"Gabriel Jesus", 83, "Normal"}, {"Darwin Nunez", 83, "Normal"},
                    {"Ivan Toney", 83, "Normal"},
                    {"Alvaro Morata", 79, "Mid"}, {"Anthony Martial", 76, "Mid"},
                    {"Callum Wilson", 75, "Mid"}}},
            {"RW", {{"Luis Figo", 95, "Legend"}, {"David Beckham", 93, "Legend"},
                    {"Arjen Robben", 93, "Legend"},
                    {"Cole Palmer", 88, "Good"}, {"Antoine Griezmann", 88, "Good"},
                    {"Michael Olise", 87, "Good"}, {"Angel Di Maria", 87, "Good"},
                    {"Nico Williams", 86, "Good"}, {"Riyad Mahrez", 86, "Good"},
                    {"Christopher Nkunku", 84, "Normal"}, {"Bradley Barcola", 84, "Normal"},
                    {"Xavi Simons", 83, "Normal"}, {"Federico Chiesa", 83, "Normal"},
                    {"Takefusa Kubo", 83, "Normal"},
                    {"Yannick Carrasco", 78, "Mid"}, {"Hakim Ziyech", 77, "Mid"},
                    {"Callum Hudson-Odoi", 76, "Mid"}, {"Steven Bergwijn", 76, "Mid"}}}
        };

        for (const auto* pool : {&d, &extra})
            for (const auto& g : *pool)
                for (const auto& p : g.players) {
                    if (get<2>(p) == "Legend")
                        players.push_back(new LegendFootballer(nextId++, get<0>(p), g.pos, get<1>(p), 5.0));
                    else
                        players.push_back(new Footballer(nextId++, get<0>(p), g.pos, get<1>(p), get<2>(p)));
                }
    }
};

static Database gDb;

enum class Phase { SETUP, BID, CHOICE, ROUND_RESULT, FINAL };

struct GameSession {
    Phase phase = Phase::SETUP;
    Manager m1{"Manager 1", 100};
    Manager m2{"Manager 2", 100};
    vector<string> order;
    int round = 0;
    shared_ptr<Footballer> visible, hidden;
    int currentBid = 0;
    int leader = 0;
    int activeTurn = 1;
    int choiceMgr = 0;
    vector<string> log;
    string flash;
    double score1 = 0, score2 = 0, prob1 = 0, prob2 = 0, roll = 0;
    int winner = 0;
    shared_ptr<Footballer> winCard, loseCard;
    string winName, loseName;
    int paid = 0;

    Manager& mgr(int i) { return i == 1 ? m1 : m2; }

    void assign(int winnerIdx, int bid) {
        Manager& w = mgr(winnerIdx);
        Manager& l = mgr(winnerIdx == 1 ? 2 : 1);
        log.clear();
        winCard.reset(); loseCard.reset();
        try {
            w.spendBudget(bid);
            w.addPlayerToSquad(visible.get());
            l.addPlayerToSquad(hidden.get());
            winCard.reset(visible->clone());
            loseCard.reset(hidden->clone());
            winName = w.getName(); loseName = l.getName(); paid = bid;
        } catch (const FootballGameException& e) {
            log.push_back(string("[Error during player assignment] ") + e.what());
        }
        phase = Phase::ROUND_RESULT;
    }

    void startGame(const string& a, const string& b) {
        m1 = Manager(a.empty() ? "Manager 1" : a, 100);
        m2 = Manager(b.empty() ? "Manager 2" : b, 100);
        order = FORMATION;
        safeShuffle([&](mt19937& rng) { shuffle(order.begin(), order.end(), rng); });
        round = 1;
        log.clear();
        startRound();
    }

    void startRound() {
        if (round > 11) { finishGame(); return; }
        const string& pos = order[round - 1];
        vector<Footballer*> pool;
        for (auto* p : gDb.players) if (p->getPosition() == pos) pool.push_back(p);
        safeShuffle([&](mt19937& rng) { shuffle(pool.begin(), pool.end(), rng); });
        visible.reset(pool[0]->clone());
        hidden.reset(pool[1]->clone());
        currentBid = 0;
        leader = 0;
        activeTurn = (round % 2 == 1) ? 1 : 2;
        log.clear();

        if (m1.getBudget() == 0 && m2.getBudget() == 0) {
            int w = (safeRandU32() % 2 == 0) ? 1 : 2;
            assign(w, 0);
            log.insert(log.begin(), "Both managers have $0! Coin flip favors " + mgr(w).getName() + ".");
        } else if (m1.getBudget() == 0 || m2.getBudget() == 0) {
            choiceMgr = (m1.getBudget() == 0) ? 2 : 1;
            phase = Phase::CHOICE;
        } else {
            phase = Phase::BID;
        }
    }

    void finishGame() {
        phase = Phase::FINAL;
        score1 = m1.getTotalTeamScore();
        score2 = m2.getTotalTeamScore();
        double w1 = pow(score1 / 100.0, 4), w2 = pow(score2 / 100.0, 4);
        prob1 = w1 / (w1 + w2) * 100.0;
        prob2 = 100.0 - prob1;
        roll = safeRollPct();
        winner = (roll <= prob1) ? 1 : 2;
    }

    void next() {
        if (phase != Phase::ROUND_RESULT) return;
        ++round;
        startRound();
    }

    void choice(bool buy) {
        if (phase != Phase::CHOICE) return;
        int other = choiceMgr == 1 ? 2 : 1;
        log.clear();
        if (buy) {
            assign(choiceMgr, 1);
        } else {
            assign(other, 0);
            log.insert(log.begin(), mgr(choiceMgr).getName() + " passed! " + mgr(other).getName() + " gets the visible player for free!");
        }
    }

    void bid(bool drop, int amount) {
        if (phase != Phase::BID) return;
        flash.clear();
        int cur = activeTurn, oth = cur == 1 ? 2 : 1;
        Manager& c = mgr(cur);

        if (drop) {
            string msg = c.getName() + (leader == 0 ? " drops out immediately!" : " DROPPED the bet!");
            assign(oth, leader == 0 ? 0 : currentBid);
            log.insert(log.begin(), msg);
            return;
        }
        int minNeeded = currentBid + 1;
        if (amount < minNeeded || amount > c.getBudget()) {
            flash = "Your bid must be between $" + to_string(minNeeded) + " and $" + to_string(c.getBudget()) + ", or drop.";
            return;
        }
        currentBid = amount;
        leader = cur;
        activeTurn = oth;
        if (mgr(oth).getBudget() < currentBid + 1) {
            string msg = mgr(oth).getName() + " only has $" + to_string(mgr(oth).getBudget()) +
                         " and cannot beat $" + to_string(currentBid) + "! Forced to drop.";
            assign(cur, currentBid);
            log.insert(log.begin(), msg);
        }
    }
};

struct Room {
    string code, hostSid, guestSid, hostName = "Manager 1", guestName = "Manager 2";
    bool started = false;
    GameSession game;
};
static map<string, Room> gRooms;

static Room* findRoomBySid(const string& sid, int& role) {
    for (auto& kv : gRooms) {
        if (kv.second.hostSid == sid) { role = 1; return &kv.second; }
        if (kv.second.guestSid == sid) { role = 2; return &kv.second; }
    }
    role = 0;
    return nullptr;
}

static string newRoomCode() {
    static const char* A = "ABCDEFGHJKMNPQRSTUVWXYZ23456789";
    string s;
    for (int i = 0; i < 6; i++) s += A[safeRandU32() % 32];
    return s;
}

namespace qrcode {

struct EccDef { int version, totalCw, eccPerBlock, g1Count, g1Data, g2Count, g2Data, dataCw; };
static const EccDef L_TABLE[10] = {
    {1,  26,  7, 1,  19, 0,  0,  19},
    {2,  44, 10, 1,  34, 0,  0,  34},
    {3,  70, 15, 1,  55, 0,  0,  55},
    {4, 100, 20, 1,  80, 0,  0,  80},
    {5, 134, 26, 1, 108, 0,  0, 108},
    {6, 172, 18, 2,  68, 0,  0, 136},
    {7, 196, 20, 2,  78, 0,  0, 156},
    {8, 242, 24, 2,  97, 0,  0, 194},
    {9, 292, 30, 2, 116, 0,  0, 232},
    {10,346, 18, 2,  67, 2, 70, 274},
};

static uint8_t gfExp[512], gfLog[256];
static bool gfInit = false;
static void initGf() {
    if (gfInit) return;
    gfInit = true;
    int x = 1;
    for (int i = 0; i < 255; i++) {
        gfExp[i] = (uint8_t)x;
        gfLog[x] = (uint8_t)i;
        x <<= 1;
        if (x & 0x100) x ^= 0x11D;
    }
    for (int i = 255; i < 512; i++) gfExp[i] = gfExp[i - 255];
}
static uint8_t gfMul(uint8_t a, uint8_t b) {
    if (a == 0 || b == 0) return 0;
    return gfExp[gfLog[a] + gfLog[b]];
}

static vector<uint8_t> rsDivisor(int degree) {
    vector<uint8_t> result((size_t)degree, 0);
    result[(size_t)degree - 1] = 1;
    uint8_t root = 1;
    for (int i = 0; i < degree; i++) {
        for (int j = 0; j < degree; j++) {
            result[j] = gfMul(result[j], root);
            if (j + 1 < degree) result[j] ^= result[j + 1];
        }
        root = gfMul(root, 2);
    }
    return result;
}

static vector<uint8_t> rsRemainder(const vector<uint8_t>& data, const vector<uint8_t>& divisor) {
    vector<uint8_t> result(divisor.size(), 0);
    for (uint8_t b : data) {
        uint8_t factor = (uint8_t)(b ^ result[0]);
        result.erase(result.begin());
        result.push_back(0);
        for (size_t i = 0; i < result.size(); i++)
            result[i] = (uint8_t)(result[i] ^ gfMul(divisor[i], factor));
    }
    return result;
}

struct Qr {
    int version = 0, size = 0;
    vector<vector<bool>> m, func;
    static Qr make(int ver) {
        Qr q; q.version = ver; q.size = ver * 4 + 17;
        q.m.assign(q.size, vector<bool>(q.size, false));
        q.func.assign(q.size, vector<bool>(q.size, false));
        return q;
    }
    void setF(int x, int y, bool dark) { m[y][x] = dark; func[y][x] = true; }
};

static void drawFinder(Qr& q, int x, int y) {
    for (int dy = -1; dy <= 7; dy++)
        for (int dx = -1; dx <= 7; dx++) {
            int xx = x + dx, yy = y + dy;
            if (xx < 0 || xx >= q.size || yy < 0 || yy >= q.size) continue;
            bool dark = (dx >= 0 && dx <= 6 && dy >= 0 && dy <= 6 &&
                         (dx == 0 || dx == 6 || dy == 0 || dy == 6 || (dx >= 2 && dx <= 4 && dy >= 2 && dy <= 4)));
            q.setF(xx, yy, dark);
        }
}

static void drawAlignment(Qr& q, int cx, int cy) {
    for (int dy = -2; dy <= 2; dy++)
        for (int dx = -2; dx <= 2; dx++)
            q.setF(cx + dx, cy + dy, max(abs(dx), abs(dy)) != 1);
}

static int formatBits(int mask) {
    int data = (0b01 << 3) | mask;
    int rem = data;
    for (int i = 0; i < 10; i++)
        rem = (rem << 1) ^ (((rem >> 9) & 1) * 0x537);
    return ((data << 10) | rem) ^ 0x5412;
}

static void drawFormat(Qr& q, int mask) {
    int bits = formatBits(mask);
    for (int i = 0; i <= 5; i++) q.setF(8, i, ((bits >> i) & 1) != 0);
    q.setF(8, 7, ((bits >> 6) & 1) != 0);
    q.setF(8, 8, ((bits >> 7) & 1) != 0);
    q.setF(7, 8, ((bits >> 8) & 1) != 0);
    for (int i = 9; i < 15; i++) q.setF(14 - i, 8, ((bits >> i) & 1) != 0);
    for (int i = 0; i < 8; i++) q.setF(q.size - 1 - i, 8, ((bits >> i) & 1) != 0);
    for (int i = 8; i < 15; i++) q.setF(8, q.size - 15 + i, ((bits >> i) & 1) != 0);
    q.setF(8, q.size - 8, true);
}

static void drawVersion(Qr& q) {
    if (q.version < 7) return;
    int rem = q.version;
    for (int i = 0; i < 12; i++)
        rem = (rem << 1) ^ (((rem >> 11) & 1) * 0x1F25);
    int bits = (q.version << 12) | rem;
    for (int i = 0; i < 18; i++) {
        bool bit = ((bits >> i) & 1) != 0;
        int a = q.size - 11 + i % 3, b = i / 3;
        q.setF(a, b, bit);
        q.setF(b, a, bit);
    }
}

static bool maskBit(int mask, int x, int y) {
    switch (mask) {
        case 0: return (x + y) % 2 == 0;
        case 1: return y % 2 == 0;
        case 2: return x % 3 == 0;
        case 3: return (x + y) % 3 == 0;
        case 4: return (x / 3 + y / 2) % 2 == 0;
        case 5: return (x * y) % 2 + (x * y) % 3 == 0;
        case 6: return ((x * y) % 2 + (x * y) % 3) % 2 == 0;
        default: return ((x + y) % 2 + (x * y) % 3) % 2 == 0;
    }
}

static long penalty(const Qr& q) {
    long pen = 0, n = q.size;
    for (int y = 0; y < n; y++) {
        int run = 1;
        for (int x = 1; x < n; x++) {
            if (q.m[y][x] == q.m[y][x - 1]) run++;
            else { if (run >= 5) pen += 3 + run - 5; run = 1; }
        }
        if (run >= 5) pen += 3 + run - 5;
    }
    for (int x = 0; x < n; x++) {
        int run = 1;
        for (int y = 1; y < n; y++) {
            if (q.m[y][x] == q.m[y - 1][x]) run++;
            else { if (run >= 5) pen += 3 + run - 5; run = 1; }
        }
        if (run >= 5) pen += 3 + run - 5;
    }
    for (int y = 0; y + 1 < n; y++)
        for (int x = 0; x + 1 < n; x++)
            if (q.m[y][x] == q.m[y][x + 1] && q.m[y][x] == q.m[y + 1][x] && q.m[y][x] == q.m[y + 1][x + 1]) pen += 3;
    static const bool W1[11] = {true,false,true,true,true,false,true,false,false,false,false};
    static const bool W2[11] = {false,false,false,false,true,false,true,true,true,false,true};
    for (int y = 0; y < n; y++)
        for (int x = 0; x + 10 < n; x++) {
            bool p1 = true, p2 = true;
            for (int k = 0; k < 11; k++) {
                if (q.m[y][x + k] != W1[k]) p1 = false;
                if (q.m[y][x + k] != W2[k]) p2 = false;
            }
            if (p1) pen += 40;
            if (p2) pen += 40;
        }
    for (int x = 0; x < n; x++)
        for (int y = 0; y + 10 < n; y++) {
            bool p1 = true, p2 = true;
            for (int k = 0; k < 11; k++) {
                if (q.m[y + k][x] != W1[k]) p1 = false;
                if (q.m[y + k][x] != W2[k]) p2 = false;
            }
            if (p1) pen += 40;
            if (p2) pen += 40;
        }
    int dark = 0;
    for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) if (q.m[y][x]) dark++;
    pen += (long)(abs(dark * 100 / (int)(n * n) - 50) / 5) * 10;
    return pen;
}

static Qr encode(const string& text) {
    initGf();
    const EccDef* def = nullptr;
    for (int i = 0; i < 10; i++) {
        int cap = L_TABLE[i].dataCw - (L_TABLE[i].version <= 9 ? 2 : 3);
        if ((int)text.size() <= cap) { def = &L_TABLE[i]; break; }
    }
    if (!def) throw FootballGameException("Join link is too long for a QR code.");
    int version = def->version;

    vector<bool> bits;
    auto append = [&](int val, int len) { for (int i = len - 1; i >= 0; i--) bits.push_back(((val >> i) & 1) != 0); };
    append(0x4, 4);
    append((int)text.size(), version <= 9 ? 8 : 16);
    for (unsigned char c : text) append(c, 8);
    int capacity = def->dataCw * 8;
    append(0, min(4, capacity - (int)bits.size()));
    while ((int)bits.size() % 8) bits.push_back(false);
    for (int pad = 0xEC; (int)bits.size() < capacity; pad ^= 0xEC ^ 0x11) append(pad, 8);
    vector<uint8_t> data(def->dataCw);
    for (int i = 0; i < def->dataCw; i++)
        for (int j = 0; j < 8; j++) if (bits[(size_t)i * 8 + j]) data[i] |= (uint8_t)(1 << (7 - j));

    vector<vector<uint8_t>> blocks, eccs;
    vector<uint8_t> div = rsDivisor(def->eccPerBlock);
    size_t idx = 0;
    int groups[2][2] = {{def->g1Count, def->g1Data}, {def->g2Count, def->g2Data}};
    for (int g = 0; g < 2; g++)
        for (int b = 0; b < groups[g][0]; b++) {
            vector<uint8_t> blk(data.begin() + (ptrdiff_t)idx, data.begin() + (ptrdiff_t)(idx + groups[g][1]));
            idx += (size_t)groups[g][1];
            blocks.push_back(blk);
            eccs.push_back(rsRemainder(blk, div));
        }
    vector<uint8_t> all;
    size_t maxD = 0;
    for (auto& b : blocks) maxD = max(maxD, b.size());
    for (size_t i = 0; i < maxD; i++)
        for (size_t j = 0; j < blocks.size(); j++)
            if (i < blocks[j].size()) all.push_back(blocks[j][i]);
    for (size_t i = 0; i < eccs[0].size(); i++)
        for (size_t j = 0; j < eccs.size(); j++) all.push_back(eccs[j][i]);

    Qr q = Qr::make(version);
    drawFinder(q, 0, 0);
    drawFinder(q, q.size - 7, 0);
    drawFinder(q, 0, q.size - 7);
    if (version >= 2) {
        static const int ALIGN[9][3] = {
            {6,18,-1},{6,22,-1},{6,26,-1},{6,30,-1},{6,34,-1},
            {6,22,38},{6,24,42},{6,26,46},{6,28,50}
        };
        const int* ap = ALIGN[version - 2];
        int num = (version >= 7) ? 3 : 2;
        for (int i = 0; i < num; i++)
            for (int j = 0; j < num; j++) {
                if ((i == 0 && j == 0) || (i == 0 && j == num - 1) || (i == num - 1 && j == 0)) continue;
                drawAlignment(q, ap[j], ap[i]);
            }
    }
    for (int i = 0; i < q.size; i++) {
        if (!q.func[6][i]) q.setF(i, 6, i % 2 == 0);
        if (!q.func[i][6]) q.setF(6, i, i % 2 == 0);
    }
    drawFormat(q, 0);
    drawVersion(q);

    int bitIdx = 0, totalBits = (int)all.size() * 8;
    for (int right = q.size - 1; right >= 1; right -= 2) {
        if (right == 6) right = 5;
        bool upward = ((right + 1) & 2) == 0;
        for (int vert = 0; vert < q.size; vert++) {
            int y = upward ? q.size - 1 - vert : vert;
            for (int j = 0; j < 2; j++) {
                int x = right - j;
                if (q.func[y][x]) continue;
                bool bit = false;
                if (bitIdx < totalBits) bit = ((all[(size_t)bitIdx >> 3] >> (7 - (bitIdx & 7))) & 1) != 0;
                q.m[y][x] = bit;
                bitIdx++;
            }
        }
    }

    Qr best;
    long bestPen = LONG_MAX;
    for (int mask = 0; mask < 8; mask++) {
        Qr t = q;
        for (int y = 0; y < t.size; y++)
            for (int x = 0; x < t.size; x++)
                if (!t.func[y][x] && maskBit(mask, x, y)) t.m[y][x] = !t.m[y][x];
        drawFormat(t, mask);
        long p = penalty(t);
        if (p < bestPen) { bestPen = p; best = t; }
    }
    return best;
}

static string qrSvg(const string& text, int scale) {
    Qr q = encode(text);
    int qz = 4;
    int dim = (q.size + qz * 2) * scale;
    ostringstream o;
    o << "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" << dim << "\" height=\"" << dim
      << "\" viewBox=\"0 0 " << dim << " " << dim << "\">"
      << "<rect width=\"" << dim << "\" height=\"" << dim << "\" fill=\"#ffffff\"/>";
    for (int y = 0; y < q.size; y++) {
        int x = 0;
        while (x < q.size) {
            if (!q.m[y][x]) { x++; continue; }
            int x0 = x;
            while (x < q.size && q.m[y][x]) x++;
            o << "<rect x=\"" << (x0 + qz) * scale << "\" y=\"" << (y + qz) * scale
              << "\" width=\"" << (x - x0) * scale << "\" height=\"" << scale << "\" fill=\"#000000\"/>";
        }
    }
    o << "</svg>";
    return o.str();
}

} // namespace qrcode

static string cardHtml(const Footballer& f, const string& label) {
    const string t = f.getTier();
    string eff = "Effective Score: " + fmt1(f.calculateEffectiveScore());
    if (f.auraBonus() > 0) eff += " &middot; +" + fmt1(f.auraBonus()) + " aura";
    return "<div class=\"pcard tier-" + t + "\"><div class=\"top\"><span class=\"chip\">" + label + "</span>"
           "<span class=\"chip tc\">" + esc(toUpper(t)) + "</span></div>"
           "<div><div class=\"rate\">" + to_string(f.getRating()) + (t == "Legend" ? "<span class=\"star\">&#9733;</span>" : "") +
           "</div><div class=\"pos\">" + esc(f.getPosition()) + "</div></div>"
           "<div class=\"foot\"><div class=\"nm\">" + esc(f.getName()) + "</div><div class=\"sub\">" + eff + "</div></div></div>";
}

static string mysteryCardHtml(const string& pos) {
    return "<div class=\"pcard mystery\"><div class=\"top\"><span class=\"chip\">MYSTERY BOX</span>"
           "<span class=\"chip tc\">&#63;&#63;&#63;</span></div>"
           "<div><div class=\"rate\">&#63;&#63;</div><div class=\"pos\">" + esc(pos) + "</div></div>"
           "<div class=\"foot\"><div class=\"nm\">Hidden Player</div>"
           "<div class=\"sub\">Unpacked by the manager who drops out</div></div></div>";
}

static string lineupHtml(const Manager& m, bool first) {
    auto slot = [&](const string& pos) -> string {
        const Footballer* p = m.findByPosition(pos);
        if (!p) return "<div class=\"slot\"><div class=\"sp\">" + pos + "</div><div class=\"se\">Empty</div></div>";
        return "<div class=\"slot f-" + p->getTier() + "\" title=\"" + esc(p->getName()) + "\"><div class=\"sp\">" + pos +
               "</div><div class=\"sn\">" + esc(p->getName()) + "</div><div class=\"sr\">" + to_string(p->getRating()) + "</div></div>";
    };
    auto row = [&](const vector<string>& ps) -> string {
        string r = "<div class=\"prow c" + to_string(ps.size()) + "\">";
        for (auto& p : ps) r += slot(p);
        return r + "</div>";
    };
    return string("<div class=\"lineup\"><div class=\"lhead\"><b class=\"") + (first ? "c-cyan" : "c-pink") + "\">" +
           esc(m.getName()) + " &mdash; 4-3-3 Lineup</b><span class=\"muted\">Budget: $" + to_string(m.getBudget()) +
           " &middot; Power " + fmt1(m.getTotalTeamScore()) + "</span></div><div class=\"pitchbox\">" +
           row({"LW", "ST", "RW"}) + row({"CM1", "CM2", "CM3"}) + row({"LB", "CB1", "CB2", "RB"}) + row({"GK"}) +
           "</div></div>";
}

static string managerBox(const Manager& m, bool left) {
    string info = "<div class=\"ms\">Squad: <b>" + to_string(m.getSquad().size()) + "</b>/11<br><span class=\"pw\">Power: " +
                  fmt1(m.getTotalTeamScore()) + "</span></div>";
    string who = "<div><div class=\"mn\">" + esc(m.getName()) + "</div><div class=\"mb\">$" + to_string(m.getBudget()) + "</div></div>";
    return string("<div class=\"mgr ") + (left ? "m1" : "m2") + "\">" + (left ? who + info : info + who) + "</div>";
}

static string hudHtml(const GameSession& s) {
    string mid;
    if (s.phase == Phase::FINAL) mid = "<span class=\"rpill\">FULL TIME</span>";
    else mid = "<span class=\"rpill\">ROUND &nbsp;" + to_string(s.round) + " OF 11</span><div class=\"mpos\">Position: <b>" +
               esc(s.order[s.round - 1]) + "</b></div>";
    return "<div class=\"hud\">" + managerBox(s.m1, true) + "<div class=\"mid\">" + mid + "</div>" + managerBox(s.m2, false) + "</div>";
}

static string logHtml(const GameSession& s) {
    string h;
    for (auto& l : s.log) h += "<div class=\"ok\">" + esc(l) + "</div>";
    return h;
}

static string waitingPanel(const string& msg) {
    return "<div class=\"card waiting\"><h3>" + esc(msg) + "</h3><p class=\"muted\">Updating automatically…</p></div>";
}

static string floorHtml(GameSession& s, int role, RenderCtx& ctx) {
    string f = "<div class=\"floor\"><div class=\"fhead\"><span>LIVE AUCTION FLOOR</span><span class=\"live\">";
    if (s.phase == Phase::CHOICE) {
        int other = s.choiceMgr == 1 ? 2 : 1;
        f += "$0 Rule</span></div>";
        f += "<div class=\"pricebox\"><small>" + esc(s.mgr(other).getName()) + " HAS $0</small><div class=\"price\">$1</div>"
             "<div class=\"psub\">Only " + esc(s.mgr(s.choiceMgr).getName()) + " can bid</div></div>";
        if (role != s.choiceMgr) {
            ctx.refresh = 2;
            f += waitingPanel("Waiting for " + s.mgr(s.choiceMgr).getName() + " to choose…") + "</div>";
            return f;
        }
        f += "<div>" + esc(s.mgr(s.choiceMgr).getName()) + ", claim <b>" + esc(s.visible->getName()) +
             "</b> for $1, or pass and take the hidden player?</div>"
             "<form method=\"post\" action=\"/play/choice\">"
             "<button name=\"choice\" value=\"1\">Buy visible player for $1</button>"
             "<button class=\"passbtn\" name=\"choice\" value=\"0\">Pass &mdash; take the hidden player</button></form></div>";
        return f;
    }
    Manager& c = s.mgr(s.activeTurn);
    Manager& o = s.mgr(s.activeTurn == 1 ? 2 : 1);
    int minNeeded = s.currentBid + 1;
    f += "Bidding Open</span></div>";
    if (!s.flash.empty()) f += "<div class=\"flash\">" + esc(s.flash) + "</div>";
    f += "<div class=\"pricebox\"><small>CURRENT HIGHEST PRICE</small><div class=\"price\">$" + to_string(s.currentBid) +
         "</div><div class=\"psub\">" +
         (s.leader == 0 ? string("No bids placed yet &mdash; opening bid!") : "Highest bidder: <b>" + esc(o.getName()) + "</b>") +
         "</div></div>";
    f += string("<div class=\"turn\"><span class=\"muted\">Turn to Act:</span><span class=\"") + (s.activeTurn == 1 ? "c-cyan" : "c-pink") +
         "\">" + esc(c.getName()) + " ($" + to_string(c.getBudget()) + " left)</span></div>";
    if (role != s.activeTurn) {
        ctx.refresh = 2;
        f += waitingPanel("Waiting for " + c.getName() + " to act…") + "</div>";
        return f;
    }
    f += "<form method=\"post\" action=\"/play/bid\"><label>Enter New Total Bid Price ($" + to_string(minNeeded) + " &ndash; $" +
         to_string(c.getBudget()) + "):</label><div class=\"bidrow\"><input type=\"number\" name=\"amount\" min=\"" +
         to_string(minNeeded) + "\" max=\"" + to_string(c.getBudget()) + "\" value=\"" + to_string(minNeeded) +
         "\" autofocus><button name=\"action\" value=\"bid\">Place Bid</button></div><div class=\"quick\">";
    for (int n : {1, 5, 10}) {
        f += "<button name=\"action\" value=\"p" + to_string(n) + "\"" + (s.currentBid + n > c.getBudget() ? " disabled" : "") +
             ">+$" + to_string(n) + "</button>";
    }
    f += "</div><button class=\"passbtn\" name=\"action\" value=\"drop\">";
    if (s.leader == 0) f += "Pass ($0) &mdash; Give Visible Player to " + esc(o.getName());
    else f += "Drop &mdash; " + esc(o.getName()) + " wins the visible player for $" + to_string(s.currentBid);
    f += "</button></form></div>";
    return f;
}

static string renderPlay(GameSession& s, int role, RenderCtx& ctx) {
    if (role == 0)
        return "<div class=\"card\"><h2>No game on this device yet</h2><p class=\"muted\">Click Host to start or scan a QR code to enter.</p>"
               "<p><a class=\"btn\" href=\"/\">Back to menu</a></p></div>";
    string b = hudHtml(s);

    if (s.phase == Phase::FINAL) {
        if (role == 2) ctx.refresh = 2;
        b += logHtml(s);
        b += "<div class=\"two\">" + lineupHtml(s.m1, true) + lineupHtml(s.m2, false) + "</div>";
        int f1 = (int)lround(s.prob1);
        b += "<div class=\"card\"><b>MATCH WIN PROBABILITIES</b>"
             "<p>" + esc(s.m1.getName()) + ": <b>" + fmt1(s.prob1) + "%</b> (score " + fmt1(s.score1) + ")<br>" +
             esc(s.m2.getName()) + ": <b>" + fmt1(s.prob2) + "%</b> (score " + fmt1(s.score2) + ")</p>"
             "<div class=\"bar\"><div style=\"width:" + to_string(f1) + "%;background:var(--cyan)\">" + fmt1(s.prob1) + "%</div>"
             "<div style=\"width:" + to_string(100 - f1) + "%;background:var(--pink)\">" + fmt1(s.prob2) + "%</div></div>"
             "<p class=\"muted\">Simulated 90 minutes (roll " + fmt1(s.roll) + " vs " + fmt1(s.prob1) + "%)</p></div>"
             "<div class=\"card winner\">&#127942; FULL TIME WINNER: " + esc(s.mgr(s.winner).getName()) + " WINS THE MATCH!</div>";
        if (role == 1)
            b += "<form method=\"post\" action=\"/play/reset\"><button>Play again (rematch)</button></form>";
        else
            b += waitingPanel("Waiting for " + s.m1.getName() + " to start a rematch…");
        return b;
    }

    if (s.phase == Phase::ROUND_RESULT) {
        b += logHtml(s);
        if (s.winCard && s.loseCard)
            b += "<div class=\"results\"><div><div class=\"rlabel g\">" + esc(s.winName) + " WON THE AUCTION &middot; -$" +
                 to_string(s.paid) + "</div>" + cardHtml(*s.winCard, "WON") + "</div><div><div class=\"rlabel m\">" +
                 esc(s.loseName) + " UNPACKED THE MYSTERY BOX</div>" + cardHtml(*s.loseCard, "MYSTERY BOX") + "</div></div>";
        if (role == 1)
            b += "<form method=\"post\" action=\"/play/next\"><button>" +
                 string(s.round < 11 ? "Continue to Round " + to_string(s.round + 1) + " &rarr;"
                                     : "Reveal Final Lineups &amp; Match Result &rarr;") + "</button></form>";
        else {
            ctx.refresh = 2;
            b += waitingPanel("Waiting for " + s.m1.getName() + " to continue…");
        }
    } else {
        const string& pos = s.order[s.round - 1];
        b += "<div class=\"arena\">" + cardHtml(*s.visible, "VISIBLE LOT") + mysteryCardHtml(pos) + floorHtml(s, role, ctx) + "</div>";
    }
    b += "<div class=\"two\">" + lineupHtml(s.m1, true) + lineupHtml(s.m2, false) + "</div>";
    b += "<p><a class=\"btn ghost small\" href=\"/\">Exit to menu</a></p>";
    return b;
}

static string playerRow(const Footballer* p, bool actions) {
    string r = "<tr><td>" + to_string(p->getId()) + "</td><td>" +
               string(p->getTier() == "Legend" ? "<b style=\"color:var(--yellow)\">" + esc(p->getName()) + " &#9733;</b>" : esc(p->getName())) +
               "</td><td>" + p->getPosition() + "</td><td><b>" + to_string(p->getRating()) + "</b></td><td>" +
               tierBadge(p->getTier()) + "</td><td>" + fmt1(p->calculateEffectiveScore()) +
               (p->auraBonus() > 0 ? " <span class=\"muted\">(+" + fmt1(p->auraBonus()) + " aura)</span>" : "") + "</td>";
    if (actions)
        r += "<td><div class=\"row\"><a class=\"btn ghost small\" href=\"/players/edit?id=" + to_string(p->getId()) + "\">Edit</a>"
             "<form method=\"post\" action=\"/players/delete\" style=\"margin:0\"><input type=\"hidden\" name=\"id\" value=\"" +
             to_string(p->getId()) + "\"><button class=\"danger small\">Delete</button></form></div></td>";
    return r + "</tr>";
}

static string tableHead(bool actions) {
    return "<table><tr><th>ID</th><th>Name</th><th>Pos</th><th>OVR</th><th>Tier</th><th>Eff. Score</th>" +
           string(actions ? "<th></th>" : "") + "</tr>";
}

static string posSelect(const string& selected, bool withAll) {
    string h = "<select name=\"pos\">";
    if (withAll) h += "<option value=\"ALL\"" + string(selected == "ALL" || selected.empty() ? " selected" : "") + ">ALL</option>";
    for (auto& p : FORMATION) h += "<option" + string(p == selected ? " selected" : "") + ">" + p + "</option>";
    return h + "</select>";
}

static string renderList(const map<string, string>& q, const string& note = "", bool noteOk = true) {
    string filter = q.count("pos") ? toUpper(q.at("pos")) : "ALL";
    if (filter.empty()) filter = "ALL";
    int page = 1;
    if (q.count("page")) parseInt(q.at("page"), page);
    vector<const Footballer*> f;
    for (auto* p : gDb.players) if (filter == "ALL" || p->getPosition() == filter) f.push_back(p);
    const int pageSize = 15;
    int totalPages = max(1, ((int)f.size() + pageSize - 1) / pageSize);
    page = max(1, min(page, totalPages));
    int start = (page - 1) * pageSize, end = min(start + pageSize, (int)f.size());

    string b = "<h2>Footballer Database (" + to_string(gDb.players.size()) + " players)</h2>";
    if (!note.empty()) b += "<div class=\"" + string(noteOk ? "ok" : "flash") + "\">" + esc(note) + "</div>";
    b += "<form method=\"get\" action=\"/players\" class=\"row\"><div><label>Filter by position</label>" +
         posSelect(filter, true) + "</div><button>Apply</button></form><div class=\"card\">" + tableHead(true);
    for (int i = start; i < end; ++i) b += playerRow(f[i], true);
    b += "</table><p class=\"muted\">Showing " + to_string(f.empty() ? 0 : start + 1) + "-" + to_string(end) + " of " +
         to_string(f.size()) + " players.</p><div class=\"row\">";
    string base = "/players?pos=" + urlEncode(filter) + "&page=";
    if (page > 1) b += "<a class=\"btn ghost\" href=\"" + base + to_string(page - 1) + "\">&larr; Prev</a>";
    b += "<span class=\"muted\">Page " + to_string(page) + "/" + to_string(totalPages) + "</span>";
    if (page < totalPages) b += "<a class=\"btn ghost\" href=\"" + base + to_string(page + 1) + "\">Next &rarr;</a>";
    return b + "</div></div>";
}

static string renderSearch(const map<string, string>& q) {
    string b = "<h2>Search Footballer</h2><form method=\"get\" action=\"/players/search\" class=\"row\">"
               "<div><label>Search by</label><select name=\"by\"><option value=\"name\"" +
               string(q.count("by") && q.at("by") == "id" ? "" : " selected") + ">Name (partial)</option><option value=\"id\"" +
               string(q.count("by") && q.at("by") == "id" ? " selected" : "") + ">ID</option></select></div>"
               "<div><label>Query</label><input name=\"q\" value=\"" + esc(q.count("q") ? q.at("q") : "") + "\"></div>"
               "<button>Search</button></form>";
    if (q.count("q") && !q.at("q").empty()) {
        vector<const Footballer*> found;
        if (q.count("by") && q.at("by") == "id") {
            int id;
            if (parseInt(q.at("q"), id)) if (auto* p = gDb.byId(id)) found.push_back(p);
        } else {
            string lq = toLower(q.at("q"));
            for (auto* p : gDb.players) if (toLower(p->getName()).find(lq) != string::npos) found.push_back(p);
        }
        b += "<div class=\"card\">";
        if (found.empty()) b += "<div class=\"flash\">No matching footballer found.</div>";
        else {
            b += tableHead(true);
            for (auto* p : found) b += playerRow(p, true);
            b += "</table>";
        }
        b += "</div>";
    }
    return b;
}

static string renderForm(const Footballer* p, const string& err) {
    bool edit = p != nullptr;
    string name = p ? p->getName() : "", pos = p ? p->getPosition() : "ST", tier = p ? p->getTier() : "Normal";
    int rating = p ? p->getRating() : 80;
    string b = string("<h2>") + (edit ? "Modify Footballer #" + to_string(p->getId()) : "Add a New Footballer") + "</h2>";
    if (!err.empty()) b += "<div class=\"flash\">" + esc(err) + "</div>";
    b += "<div class=\"card\"><form method=\"post\" action=\"" + string(edit ? "/players/edit" : "/players/add") + "\">";
    if (edit) b += "<input type=\"hidden\" name=\"id\" value=\"" + to_string(p->getId()) + "\">";
    b += "<label>Name</label><input name=\"name\" required maxlength=\"40\" value=\"" + esc(name) + "\">"
         "<label>Position</label>" + posSelect(pos, false) +
         "<label>Overall rating (1-99)</label><input type=\"number\" name=\"rating\" min=\"1\" max=\"99\" value=\"" + to_string(rating) + "\">";
    if (!edit) {
        b += "<label>Tier</label><select name=\"tier\"><option>Mid</option><option selected>Normal</option><option>Good</option><option>Legend</option></select>"
             "<label>Legend aura bonus (only for Legend)</label><input type=\"number\" step=\"0.5\" name=\"aura\" value=\"5.0\">";
    }
    b += "<br><br><button>" + string(edit ? "Save changes" : "Add to pool") + "</button></form></div>";
    return b;
}

static string renderMenu() {
    return "<h2>FOOTBALL AUCTION</h2>"
           "<div class=\"menugrid\">"
           "<form method=\"post\" action=\"/host\"><label>Your name</label>"
           "<input name=\"p1\" maxlength=\"30\" value=\"Manager 1\" style=\"width:100%;margin-bottom:14px\">"
           "<button class=\"bigbtn\">&#9917; HOST<small>Show QR code to enter</small></button></form>"
           "<form method=\"post\" action=\"/join\"><label>Room code</label>"
           "<input name=\"room\" maxlength=\"8\" placeholder=\"e.g. K7Q2XP\" style=\"width:100%;margin-bottom:14px;text-transform:uppercase\">"
           "<button class=\"bigbtn join\">&#128241; ENTER<small>Or scan the QR code</small></button></form>"
           "</div>"
           "<div class=\"card\"><div class=\"row\">"
           "<a class=\"btn ghost\" href=\"/players\">Player pool</a><a class=\"btn ghost\" href=\"/players/add\">Add player</a>"
           "<a class=\"btn ghost\" href=\"/players/search\">Search</a></div></div>";
}

static string effectiveBaseUrl(const RenderCtx& ctx) {
    if (!ctx.hostHeader.empty()) {
        string scheme = "http";
        string p = toLower(ctx.protoHeader);
        if (p.find("https") != string::npos) scheme = "https";
        else if (ctx.hostHeader.find(":443") != string::npos) scheme = "https";
        return scheme + "://" + ctx.hostHeader;
    }
    return "http://" + gLanIp + ":" + to_string(gPort);
}

static string renderHostRoom(Room& r, RenderCtx& ctx) {
    string joinUrl = effectiveBaseUrl(ctx) + "/join/" + r.code;
    string b = "<h2>Room <span class=\"roomcode\">" + r.code + "</span></h2>";
    if (r.guestSid.empty()) {
        b += "<div class=\"qrwrap\">" + qrcode::qrSvg(joinUrl, 6) + "</div>"
             "<p style=\"word-break:break-all\"><a class=\"btn ghost\" href=\"/join/" + r.code + "\">" + esc(joinUrl) + "</a></p>"
             "<div class=\"card waiting\"><h3>Scan QR code or enter code <span class=\"roomcode\" style=\"font-size:22px;letter-spacing:4px\">" + r.code + "</span></h3></div>";
        ctx.refresh = 2;
    } else {
        b += "<div class=\"ok\"><b>" + esc(r.guestName) + "</b> joined</div>"
             "<form method=\"post\" action=\"/start\"><button class=\"bigbtn\" style=\"width:100%\">START</button></form>";
    }
    b += "<p><a class=\"btn ghost small\" href=\"/\">Back</a></p>";
    return b;
}

static string renderGuestWaiting(Room& r, RenderCtx& ctx) {
    ctx.refresh = 2;
    return "<div class=\"card waiting\"><h3>In room <span class=\"roomcode\" style=\"font-size:22px;letter-spacing:4px\">" + r.code +
           "</span></h3><p class=\"muted\">Waiting for " + esc(r.hostName) + " to start&hellip;</p></div>"
           "<p><a class=\"btn ghost small\" href=\"/\">Back</a></p>";
}

static string renderJoinForm(const string& code, const string& err) {
    string b = "<h2>Enter Room</h2>";
    if (!err.empty()) b += "<div class=\"flash\">" + esc(err) + "</div>";
    b += "<div class=\"card\"><form method=\"post\" action=\"/join\">"
         "<label>Room code</label><input name=\"room\" required maxlength=\"8\" value=\"" + esc(code) + "\" style=\"text-transform:uppercase\">"
         "<label>Your name</label><input name=\"p2\" maxlength=\"30\" value=\"Manager 2\">"
         "<br><br><button>Enter</button></form></div>"
         "<p><a class=\"btn ghost small\" href=\"/\">Back</a></p>";
    return b;
}

struct Request {
    string method, path;
    map<string, string> query, form, cookies, headers;
};

struct Response {
    int status = 200;
    string body;
    string location;
};

static Response html(const RenderCtx& ctx, const string& title, const string& body) {
    Response r;
    r.body = page(ctx, title, body);
    return r;
}
static Response redirect(const string& to) { Response r; r.status = 303; r.location = to; return r; }

static GameSession gDummy;

static Response route(const Request& rq, const string& sid, RenderCtx& ctx) {
    lock_guard<mutex> lk(gStateMutex);
    ctx.poolCount = (int)gDb.players.size();
    if (rq.headers.count("host")) ctx.hostHeader = rq.headers.at("host");
    if (rq.headers.count("x-forwarded-proto")) ctx.protoHeader = rq.headers.at("x-forwarded-proto");

    int role = 0;
    Room* room = findRoomBySid(sid, role);
    const string& p = rq.path;
    bool post = rq.method == "POST";
    auto F = [&](const string& k) { auto it = rq.form.find(k); return it == rq.form.end() ? string() : it->second; };

    if (p == "/") return html(ctx, "Menu", renderMenu());

    if (post && p == "/host") {
        string code = newRoomCode();
        while (gRooms.count(code)) code = newRoomCode();
        Room r;
        r.code = code;
        r.hostSid = sid;
        r.hostName = F("p1").empty() ? "Manager 1" : F("p1");
        gRooms[code] = r;
        return redirect("/room/host");
    }
    if (p == "/room/host") {
        if (!room || role != 1)
            return html(ctx, "Host", "<div class=\"card\"><h2>Nothing to host here</h2><p><a class=\"btn\" href=\"/\">Back</a></p></div>");
        if (room->started) return redirect("/play");
        return html(ctx, "Host", renderHostRoom(*room, ctx));
    }
    if (p == "/room/guest") {
        if (!room || role != 2)
            return html(ctx, "Enter", renderJoinForm("", "Scan the QR code or enter a room code first."));
        if (room->started) return redirect("/play");
        return html(ctx, "Waiting", renderGuestWaiting(*room, ctx));
    }
    if (post && p == "/start") {
        if (!room || role != 1) return redirect("/");
        if (room->guestSid.empty()) return redirect("/room/host");
        room->started = true;
        room->game.startGame(room->hostName, room->guestName);
        return redirect("/play");
    }

    if (p == "/join" && post) {
        string code = toUpper(F("room"));
        auto it = gRooms.find(code);
        if (it == gRooms.end())
            return html(ctx, "Enter", renderJoinForm(code, "Room '" + code + "' not found."));
        Room& r = it->second;
        if (!r.guestSid.empty() && r.guestSid != sid)
            return html(ctx, "Enter", renderJoinForm(code, "Room is full."));
        r.guestSid = sid;
        r.guestName = F("p2").empty() ? "Manager 2" : F("p2");
        return redirect("/room/guest");
    }
    if (p == "/join") {
        string code = rq.query.count("room") ? toUpper(rq.query.at("room")) : "";
        return html(ctx, "Enter", renderJoinForm(code, ""));
    }
    if (p.rfind("/join/", 0) == 0) {
        string code = toUpper(p.substr(6));
        if (!gRooms.count(code))
            return html(ctx, "Enter", renderJoinForm(code, "Room '" + code + "' not found."));
        return html(ctx, "Enter", renderJoinForm(code, ""));
    }

    if (post && p == "/play/bid") {
        if (room && room->started && room->game.phase == Phase::BID && role == room->game.activeTurn) {
            int amt = 0;
            parseInt(F("amount"), amt);
            string act = F("action");
            if (act.size() >= 2 && act[0] == 'p') { int n = 0; if (parseInt(act.substr(1), n)) amt = room->game.currentBid + n; }
            room->game.bid(act == "drop", amt);
        }
        return redirect("/play");
    }
    if (post && p == "/play/choice") {
        if (room && room->started && room->game.phase == Phase::CHOICE && role == room->game.choiceMgr)
            room->game.choice(F("choice") == "1");
        return redirect("/play");
    }
    if (post && p == "/play/next") {
        if (room && room->started && role == 1) room->game.next();
        return redirect("/play");
    }
    if (post && p == "/play/reset") {
        if (room && role == 1) {
            string h = room->hostName, g = room->guestName;
            room->game = GameSession();
            room->game.startGame(h, g);
        }
        return redirect("/play");
    }
    if (p == "/play") {
        if (!room) return html(ctx, "Play", renderPlay(gDummy, 0, ctx));
        if (!room->started) return redirect(role == 2 ? "/room/guest" : "/room/host");
        return html(ctx, "Play", renderPlay(room->game, role, ctx));
    }

    if (p == "/players") return html(ctx, "Database", renderList(rq.query));
    if (p == "/players/search") return html(ctx, "Search", renderSearch(rq.query));

    if (p == "/players/add") {
        if (!post) return html(ctx, "Add", renderForm(nullptr, ""));
        try {
            string name = F("name"), pos = toUpper(F("pos"));
            int rating = 0;
            if (name.empty()) throw FootballGameException("Name cannot be empty.");
            if (!Database::isValidPosition(pos)) throw FootballGameException("Invalid position.");
            if (!parseInt(F("rating"), rating)) throw FootballGameException("Rating must be a number.");
            string tier = F("tier");
            if (tier == "Legend") {
                double aura = 5.0;
                try { aura = stod(F("aura")); } catch (...) {}
                gDb.players.push_back(new LegendFootballer(gDb.nextId++, name, pos, rating, aura));
            } else {
                if (tier != "Mid" && tier != "Normal" && tier != "Good") tier = "Normal";
                gDb.players.push_back(new Footballer(gDb.nextId++, name, pos, rating, tier));
            }
            ctx.poolCount = (int)gDb.players.size();
            return html(ctx, "Database", renderList({{"pos", pos}}, "Added " + name + "!"));
        } catch (const FootballGameException& e) {
            return html(ctx, "Add", renderForm(nullptr, e.what()));
        }
    }

    if (p == "/players/edit") {
        int id = 0;
        parseInt(post ? F("id") : (rq.query.count("id") ? rq.query.at("id") : ""), id);
        Footballer* pl = gDb.byId(id);
        if (!pl) return html(ctx, "Database", renderList({}, "Footballer not found.", false));
        if (!post) return html(ctx, "Edit", renderForm(pl, ""));
        try {
            string name = F("name"), pos = toUpper(F("pos"));
            int rating = 0;
            if (!parseInt(F("rating"), rating)) throw FootballGameException("Rating must be a number.");
            if (!Database::isValidPosition(pos)) throw FootballGameException("Invalid position.");
            pl->setRating(rating);
            if (!name.empty()) pl->setName(name);
            pl->setPosition(pos);
            return html(ctx, "Database", renderList({{"pos", "ALL"}}, "Updated!"));
        } catch (const FootballGameException& e) {
            return html(ctx, "Edit", renderForm(pl, e.what()));
        }
    }

    if (post && p == "/players/delete") {
        int id = 0;
        parseInt(F("id"), id);
        for (auto it = gDb.players.begin(); it != gDb.players.end(); ++it) {
            if ((*it)->getId() == id) {
                string pos = (*it)->getPosition(), name = (*it)->getName();
                if (gDb.countPos(pos) <= 2)
                    return html(ctx, "Database", renderList({{"pos", pos}}, "At least 2 players needed in " + pos + ".", false));
                delete *it;
                gDb.players.erase(it);
                ctx.poolCount = (int)gDb.players.size();
                return html(ctx, "Database", renderList({{"pos", pos}}, "Deleted " + name));
            }
        }
        return html(ctx, "Database", renderList({}, "Footballer not found.", false));
    }

    Response r = html(ctx, "Not found", "<h2>404</h2><a class=\"btn\" href=\"/\">Back</a>");
    r.status = 404;
    return r;
}

static string newSid() {
    static const char* hex = "0123456789abcdef";
    string s;
    for (int i = 0; i < 32; ++i) s += hex[safeRandU32() % 16];
    return s;
}

static string detectLanIp() {
    char hostname[256] = {0};
    if (gethostname(hostname, sizeof(hostname) - 1) == 0) {
        addrinfo hints{};
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_STREAM;
        addrinfo* res = nullptr;
        if (getaddrinfo(hostname, nullptr, &hints, &res) == 0) {
            for (addrinfo* ai = res; ai; ai = ai->ai_next) {
                auto* a = reinterpret_cast<sockaddr_in*>(ai->ai_addr);
                string ip = inet_ntoa(a->sin_addr);
                if (ip.rfind("127.", 0) != 0) { freeaddrinfo(res); return ip; }
            }
            freeaddrinfo(res);
        }
    }
    sock_t s = socket(AF_INET, SOCK_DGRAM, 0);
    if (s >= 0) {
        sockaddr_in dst{};
        dst.sin_family = AF_INET;
        dst.sin_port = htons(80);
        inet_pton(AF_INET, "8.8.8.8", &dst.sin_addr);
        if (connect(s, reinterpret_cast<sockaddr*>(&dst), sizeof dst) == 0) {
            sockaddr_in local{};
#ifdef _WIN32
            int len = sizeof local;
#else
            socklen_t len = sizeof local;
#endif
            if (getsockname(s, reinterpret_cast<sockaddr*>(&local), &len) == 0) {
                string ip = inet_ntoa(local.sin_addr);
                CLOSESOCK(s);
                if (!ip.empty()) return ip;
            }
        }
        CLOSESOCK(s);
    }
    return "127.0.0.1";
}

static void handleClient(sock_t fd) {
#ifdef _WIN32
    DWORD tv = 5000;
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, (const char*)&tv, sizeof tv);
#else
    timeval tv{5, 0};
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
#endif

    string data;
    char buf[4096];
    size_t headerEnd = string::npos;
    while (headerEnd == string::npos && data.size() < 65536) {
        ssize_t_ n = recv(fd, buf, sizeof buf, 0);
        if (n <= 0) { CLOSESOCK(fd); return; }
        data.append(buf, n);
        headerEnd = data.find("\r\n\r\n");
    }
    if (headerEnd == string::npos) { CLOSESOCK(fd); return; }

    string head = data.substr(0, headerEnd);
    istringstream hs(head);
    Request rq;
    string line, target, version;
    getline(hs, line);
    istringstream ls(line);
    ls >> rq.method >> target >> version;

    size_t contentLength = 0;
    while (getline(hs, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        size_t c = line.find(':');
        if (c == string::npos) continue;
        string k = toLower(line.substr(0, c)), v = line.substr(c + 1);
        while (!v.empty() && v[0] == ' ') v.erase(0, 1);
        rq.headers[k] = v;
        if (k == "content-length") contentLength = (size_t)max(0, atoi(v.c_str()));
        if (k == "cookie") {
            istringstream cs(v);
            string part;
            while (getline(cs, part, ';')) {
                while (!part.empty() && part[0] == ' ') part.erase(0, 1);
                size_t eq = part.find('=');
                if (eq != string::npos) rq.cookies[part.substr(0, eq)] = part.substr(eq + 1);
            }
        }
    }
    contentLength = min<size_t>(contentLength, 65536);
    string body = data.substr(headerEnd + 4);
    while (body.size() < contentLength) {
        ssize_t_ n = recv(fd, buf, sizeof buf, 0);
        if (n <= 0) break;
        body.append(buf, n);
    }
    body.resize(min(body.size(), contentLength));

    size_t qm = target.find('?');
    rq.path = target.substr(0, qm);
    if (qm != string::npos) rq.query = parseUrlEncoded(target.substr(qm + 1));
    if (rq.method == "POST") rq.form = parseUrlEncoded(body);

    string sid = rq.cookies.count("sid") ? rq.cookies["sid"] : "";
    bool fresh = false;
    if (sid.empty()) { sid = newSid(); fresh = true; }

    RenderCtx ctx;
    ctx.navActive = rq.path.rfind("/players", 0) == 0 ? "pool" :
                    (rq.path.rfind("/play", 0) == 0 || rq.path.rfind("/room", 0) == 0) ? "play" : "";

    Response r;
    try {
        r = route(rq, sid, ctx);
    } catch (const exception& e) {
        lock_guard<mutex> lk(gStateMutex);
        ctx.poolCount = (int)gDb.players.size();
        r = html(ctx, "Error", "<h2>Server error</h2><div class=\"flash\">" + esc(e.what()) + "</div>");
        r.status = 500;
    }

    const char* statusText = r.status == 200 ? "OK" : r.status == 303 ? "See Other" : r.status == 404 ? "Not Found" : "Internal Server Error";
    ostringstream out;
    out << "HTTP/1.1 " << r.status << " " << statusText << "\r\n"
        << "Content-Type: text/html; charset=utf-8\r\n"
        << "Content-Length: " << r.body.size() << "\r\n"
        << "Cache-Control: no-store\r\nConnection: close\r\n";
    if (fresh) out << "Set-Cookie: sid=" << sid << "; Path=/; HttpOnly; SameSite=Lax\r\n";
    if (!r.location.empty()) out << "Location: " << r.location << "\r\n";
    out << "\r\n" << r.body;
    string resp = out.str();
    size_t sent = 0;
    while (sent < resp.size()) {
        ssize_t_ n = send(fd, resp.data() + sent, resp.size() - sent, 0);
        if (n <= 0) break;
        sent += n;
    }
    CLOSESOCK(fd);
}

#ifndef QR_STANDALONE
int main(int argc, char** argv) {
#ifdef _WIN32
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) { cerr << "WSAStartup failed\n"; return 1; }
#else
    signal(SIGPIPE, SIG_IGN);
#endif
    int port = argc > 1 ? atoi(argv[1]) : 8080;
    if (const char* envPort = getenv("PORT")) port = atoi(envPort);
    gPort = port;
    gLanIp = detectLanIp();

    sock_t srv = socket(AF_INET, SOCK_STREAM, 0);
    int one = 1;
    setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, (const char*)&one, sizeof one);
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons((uint16_t)port);
    if (bind(srv, (sockaddr*)&addr, sizeof addr) < 0 || listen(srv, 64) < 0) {
        perror("bind/listen");
        return 1;
    }
    cout << "Running on http://localhost:" << port << endl;

    while (true) {
        sock_t fd = accept(srv, nullptr, nullptr);
#ifdef _WIN32
        if (fd == INVALID_SOCKET) continue;
#else
        if (fd < 0) continue;
#endif
        thread(handleClient, fd).detach();
    }
}
#else
int main(int argc, char** argv) {
    string url = argc > 1 ? argv[1] : "http://192.168.1.15:8080/join/K7Q2XP";
    cout << qrcode::qrSvg(url, 8) << endl;
    return 0;
}
#endif
