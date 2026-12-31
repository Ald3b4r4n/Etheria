// A simulação: determinística, em inteiros, 20 passos por segundo. Não conhece tela nem som;
// avisa o que aconteceu por uma lista de eventos.
#pragma once
#include "data/scenario.h"

constexpr int kTicksPerSecond = 20;
constexpr int kMaxPlayers = 8;
constexpr int kNeutral = kMaxPlayers;  // dono das construções sem dono
constexpr int kWild = kMaxPlayers + 1; // feras e bandos do mapa: atacam quem chega perto
constexpr int kOwners = kMaxPlayers + 2;
constexpr int kMaxEnts = 6000;
constexpr int kQueueMax = 6;
constexpr int kMaxHeroLevel = 50;

using EntId = u32; // índice nos 16 bits de baixo, geração nos de cima; 0 = nenhum
inline int secs(int s) { return s * kTicksPerSecond; }

enum class Kind : u8 { None, Unit, Building };
enum class Act : u8 { Idle, Move, AttackMove, Attack, Hold, Build, Repair, Convert, Enter, Patrol, Follow, Cast };
enum Status : u8 { stAwe, stFear, stTerror, stChaos, stPoison, stDisease, stFrozen, stBurning, stStun, stFury, kStatuses };
enum Spell : u8 { kSpellHeal, kSpellBolt, kSpellSummon, kSpellFury, kSpellRecall, kSpellFear, kFirstSpells,
	// As de baixo o herói precisa aprender (HeroSetup::spells).
	kSpellFireRing = kFirstSpells, kSpellIceStorm, kSpellPoison, kSpellStun, kSpellAwe, kSpellLearn, kSpellRepair, kSpellAcquire, kSpellDaemon, kSpellGolem, kSpellSpiders,
	kSpellArmageddon, kSpellCount };
enum Attr : u8 { kStrength, kDexterity, kIntelligence, kCharisma, kAttrs };

/// O que os itens e as bênçãos da campanha somam ao herói. Os sete do fim são resistência por tipo de dano.
enum HeroBonus : u8 { hbCombat, hbDamage, hbArmor, hbLife, hbMana, hbSpeed, hbLifeRegen, hbManaRegen, hbResist, hbMorale, hbCommand, hbAttackSpeed,
	hbSpell, hbVampire, hbCrit, hbView, hbSpellRange, hbThrift, hbNoPoison, hbNoDisease, hbGuard, kHeroBonuses = hbGuard + 7 };

struct SpellInfo {
	int mana, range, radius, cooldown; // células e segundos
	bool needsPoint;
};
extern const SpellInfo kSpellInfo[kSpellCount];

struct Order {
	Act act = Act::Idle;
	EntId target = 0;
	i16 x = 0, y = 0;
	Code code;
	u8 arg = 0;
};

struct QueueItem {
	Code code;
	ItemKind kind = kItemUnit;
	i32 left = 0, total = 1; // passos
	Cost paid {};
	bool started = false;
};

constexpr u8 kTurned = 12; // prédio virado para o outro lado: arte e base espelhadas

struct Ent {
	EntId id = 0;
	Kind kind = Kind::None;
	u8 owner = kNeutral;
	i8 race = -1; // raça de quem construiu: define o que o prédio produz
	i16 def = -1;
	i32 x = 0, y = 0, px = 0, py = 0; // pixels x256, agora e no passo anterior
	i16 cx = 0, cy = 0;               // célula ocupada (o destino, enquanto anda)
	u8 dir = 4;                       // 0 = norte, no sentido horário; nos prédios, kTurned ou o normal
	i32 hp = 1, maxHp = 1;
	i32 xp = 0;
	i16 level = 0, kills = 0;
	Order order;
	std::vector<Order> queue;
	std::vector<u32> path; // células, a próxima no fim
	bool moving = false, hidden = false;
	u8 stuck = 0;
	i32 waitUntil = 0;
	i32 goalX = -1, goalY = -1;
	EntId foe = 0; // alvo escolhido sozinho
	i32 nextAttack = 0, strikeAt = 0;
	EntId strikeTarget = 0;
	Anim anim = kStand;
	i32 animStart = 0;
	std::array<i32, kStatuses> until {};
	EntId inside = 0; // dentro de qual prédio
	EntId hurtBy = 0;
	i32 hurtAt = -100000, bornAt = 0;
	// Prédios
	i32 progress = 0, work = 0; // obra: passos feitos e total
	bool built = true;
	std::vector<QueueItem> items;
	std::vector<EntId> guests;
	Order rally;
	i32 convert = 0;
	u8 convertBy = kNeutral;
	i32 bank = 0; // fração da renda da mina ou do custo do reparo
	// Herói
	i16 tag = 0;   // veterano do séquito: posição na lista de quem começou a partida, a partir de 1
	i16 title = 0; // nome próprio: posição em World::titles, a partir de 1
	bool hero = false;
	std::array<u8, kAttrs> attr {};
	u8 points = 0;
	i32 mana = 0, maxMana = 0;
	std::array<i32, kSpellCount> ready {};
};

struct Shot {
	EntId from = 0, to = 0;
	u8 owner = kNeutral;
	Code art;
	i32 x = 0, y = 0, px = 0, py = 0, tx = 0, ty = 0, speed = 0;
	int damage = 0, type = 0;
	bool crit = false, splash = false;
	u32 abilities = 0;
};

enum class Ev : u8 { Attack, Shoot, Hit, Crit, Death, BuildStart, BuildDone, BuildLost, UnitReady, ResearchDone, UpgradeDone,
	Converted, LevelUp, Cast, UnderAttack, NoResources, NoRoom, NoArmy, Blocked, Win, Lose, Summon, Repair, CantReach, Ack,
	Scene, Sound, Blast, // dos gatilhos do cenário; arg = gatilho * 4 + efeito (Blast: o desenho)
	Impact }; // o projétil chegou; code = o desenho dele, arg = tipo de dano, mais 16 se acerta em volta
struct Event {
	Ev type;
	EntId ent = 0;
	i32 x = 0, y = 0;
	Code code;
	int player = -1, arg = 0;
};

enum class Ctl : u8 { Closed, Human, Ai };
struct HeroSetup {
	std::string name;
	int level = 1, xp = 0;
	std::array<u8, kAttrs> attr { 3, 3, 3, 3 };
	int points = 0;
	std::array<i16, kHeroBonuses> bonus {};
	u32 spells = 0; // um bit por magia aprendida, além das que todo herói já sabe; o bit 31 é a trapaça que libera todas
};
struct Troop { // quem já começa em campo
	Code code;
	int level = 0, xp = 0, tag = 0;
	std::string name;
};
enum class Mind : u8 { Normal, Still, March }; // joga tudo; só guarda; sem castelo, marcha contra o inimigo
struct PlayerSetup {
	Ctl ctl = Ctl::Closed;
	int race = 0, team = 0, color = 0, level = 1; // level: dificuldade da IA, 0..3
	std::string name;
	HeroSetup hero;
	bool noHero = false;
	int resources = -1; // -1 = o da partida
	Mind mind = Mind::Normal;
	std::vector<Troop> troops;
	int points = 0; // pontos de exército a gastar em tropas da raça
};
/// Como se vence. Os quatro do meio contam a partir do prazo.
enum class Goal : u8 { Standard, Pitched, Assassins, Raze, KillArmies, Fortress, RazeFest, SlugFest, King };
struct GameSetup {
	std::array<PlayerSetup, kMaxPlayers> players;
	int resources = 500; // de cada recurso, no começo
	bool heroes = true, explored = false;
	bool wild = true;     // feras e bandos do mapa
	bool scripted = false; // campanha: cada lado no seu lugar e gatilhos do cenário valendo
	bool castles = true;
	bool fog = true; // falso: o que já foi visto continua à vista das pessoas
	Goal goal = Goal::Standard;
	u32 seed = 1;
};

/// Números das condições e dos efeitos nos arquivos de cenário (só os que a campanha usa).
namespace trig {
enum Cond { cTime, cUnitAt, cHeroAt, cBuild, cMake, cKillUnit, cKillUnitOf, cItem, cRaze, cRazeOf, cSideOut = 33, cCounter, cHeroDead };
enum Effect { eDamage = 0, eFlag = 2, eWin, eLose, eUnits, eBlast, eSound, eRain = 15, eDay = 17, eNamed = 20, eReveal = 25, eScene, eClock,
	eCounterOn = 31, eCounterSet = 33, eCounterAdd };
}

/// Estado dos gatilhos do cenário.
struct Script {
	struct State {
		i32 next = 0; // passo em que o de tempo dispara de novo; nos de contagem, o que já foi usado
		i32 rest = 0; // descansa até este passo
		u16 times = 0;
		u8 over = 0, pad = 0;
	};
	struct Tally { // quantas vezes o lado fez isto
		u8 player = 0, what = 0;
		u16 pad = 0;
		u32 key = 0;
		i32 n = 0;
	};
	std::vector<MapTrigger> triggers;
	std::vector<State> state;
	std::vector<Tally> tally;
	u32 flags = 0;
	i32 counter = 0, clockEnd = 0; // clockEnd: passo em que o relógio zera (0 = parado)
	i32 clockFlag = -1, rain = 0, night = 0;
	bool counterOn = false;
	Goal goal = Goal::Standard;
	bool castles = true, fog = true;
	i32 deadline = 0;
};

struct Cheats {
	bool instant = false, god = false, oneHit = false, reveal = false, freeArmy = false, freeCost = false, allTech = false, mana = false;
};

struct AiState {
	i32 nextThink = 0, nextWave = 0, waveSize = 6;
	bool attacking = false;
	i16 lastFailX = -1, lastFailY = -1;
};

struct Player {
	Ctl ctl = Ctl::Closed;
	int race = 0, team = 0, color = 0, level = 1;
	std::string name;
	HeroSetup heroSetup;
	std::array<i32, kResCount> res {};
	std::vector<bool> techs;                          // pesquisas prontas
	std::vector<std::array<i16, kStats>> bonus;       // por UnitDef
	std::array<i16, kStats> common {};                // bônus que não dependem de unidade
	EntId hero = 0;
	i32 heroBack = 0; // quando o herói pode voltar
	bool heroFell = false, asleep = false; // o herói já caiu; lado sem nada em campo, que ainda não conta
	Mind mind = Mind::Normal;
	std::vector<Troop> survivors; // do séquito, quando a partida se perdeu
	int startX = 0, startY = 0;
	int armies = 0, limit = 0, keepLevel = -1;
	bool defeated = false;
	int kills = 0, lost = 0, made = 0, razed = 0, built = 0;
	i64 gathered = 0;
	Cheats cheats;
	AiState ai;
	i32 lastAlarm = -100000;
};

enum class CmdType : u8 { Order, Produce, CancelItem, Rally, Demolish, Spend, Cheat, Eject, Trade, Resign, Flag };
enum CheatId : u8 { chResources, chInstant, chGod, chOneHit, chReveal, chFreeArmy, chFreeCost, chAllTech, chMana, chHeroLevel, chSpawn, chHeal, chKill,
	chConvert, chWin, chLose, chPassiveAi, chSpells, chCount };
struct Cmd {
	CmdType type = CmdType::Order;
	u8 player = 0;
	Order order;
	std::vector<EntId> ids;
	Code code;
	int arg = 0, x = 0, y = 0;
	bool queued = false;
};

enum class Why : u8 { Ok, NeedsBuilding, NeedsResources, NeedsArmy, QueueFull, Done, Busy, NoPlace };

class World {
public:
	bool start(const Rules &rules, const Scenario &map, const GameSetup &setup);
	void tick();
	void command(const Cmd &c);

	// Estado
	const Rules *rules = nullptr;
	int w = 0, h = 0, now = 0;
	std::vector<Ent> ents;
	std::vector<int> alive; // índices em uso, em ordem
	std::vector<Shot> shots;
	std::vector<Event> events; // do passo atual; quem desenha consome
	std::array<Player, kOwners> players;
	Script script;
	std::vector<std::string> titles; // nomes próprios de tropas
	std::vector<u8> ground;        // CellKind do mapa
	std::vector<EntId> building;   // prédio que bloqueia a célula
	std::vector<EntId> onGround, onAir;
	std::vector<u16> visible, explored; // um bit por jogador
	int winner = -1; // time vencedor
	bool passiveAi = false;
	Rng rng;

	// Consultas
	Ent *get(EntId id);
	const Ent *get(EntId id) const { return const_cast<World *>(this)->get(id); }
	const UnitDef &unit(const Ent &e) const { return rules->units[size_t(e.def)]; }
	const BuildDef &build(const Ent &e) const { return rules->builds[size_t(e.def)]; }
	Code codeOf(const Ent &e) const { return e.kind == Kind::Unit ? unit(e).code : build(e).code; }
	bool night() const { return now < script.night; }
	bool in(int cx, int cy) const { return cx >= 0 && cy >= 0 && cx < w && cy < h; }
	size_t at(int cx, int cy) const { return size_t(cy * w + cx); }
	bool allied(int a, int b) const { return a == b || (a < kNeutral && b < kNeutral && players[size_t(a)].team == players[size_t(b)].team); }
	bool hostile(int a, int b) const { return !allied(a, b) && a != kNeutral && b != kNeutral; }
	int heroBonus(const Ent &e, int what) const { return e.hero && e.owner < kNeutral ? players[e.owner].heroSetup.bonus[size_t(what)] : 0; }
	bool learned(const Ent &h, int spell) const { return spell < kFirstSpells || (h.owner < kNeutral && ((players[h.owner].heroSetup.spells >> spell | players[h.owner].heroSetup.spells >> 31) & 1)); }
	int manaCost(const Ent &h, int spell) const { return std::max(1, kSpellInfo[spell].mana * (100 - std::clamp(heroBonus(h, hbThrift), -50, 75)) / 100); }
	int spellReach(const Ent &h, int spell) const { return kSpellInfo[spell].range * (100 + std::clamp(heroBonus(h, hbSpellRange), 0, 100)) / 100; }
	/// Quanto a unidade pesa nos pontos do exército inicial.
	static int pointsOf(const UnitDef &u);
	static bool enlists(const UnitDef &u); // entra no exército da campanha
	const std::string *titleOf(const Ent &e) const { return e.title > 0 && size_t(e.title) <= titles.size() ? &titles[size_t(e.title - 1)] : nullptr; }
	bool sees(int player, int cx, int cy) const { return in(cx, cy) && (visible[at(cx, cy)] >> player & 1); }
	bool sees(int player, const Ent &e) const;
	bool knows(int player, int cx, int cy) const { return in(cx, cy) && (explored[at(cx, cy)] >> player & 1); }
	int combatOf(const Ent &e) const;
	int speedOf(const Ent &e) const;
	int armorOf(const Ent &e) const;
	int damageOf(const Ent &e) const;
	int rangeOf(const Ent &e) const;
	int viewOf(const Ent &e) const;
	int resistOf(const Ent &e) const;
	int typeOf(const Ent &e) const;
	int levelXp(int level) const { return level * (level + 1); }
	int heroXp(int level) const { return 15 * level * (level + 1); }
	bool has(const Ent &e, Status s) const { return e.until[s] > now; }
	bool hasTech(int player, Code c) const;
	bool hasBuilding(int player, Code c) const; // vale um nível maior da mesma cadeia
	int stockLimit(int player) const { return 500 + 500 * (players[size_t(player)].keepLevel + 1); }
	Why canMake(int player, const Ent &b, Code item, Code *missing = nullptr) const;
	Why canBuild(int player, Code building, Code *missing = nullptr) const;
	bool fits(Code building, int cx, int cy, int player, EntId ignore = 0, bool turned = false) const;
	static bool turned(const Ent &e) { return e.kind == Kind::Building && e.dir == kTurned; }
	/// Raio de comando de um herói ou general, em células: o que está dentro recebe os bônus e pode ser convertido.
	int commandRadius(const Ent &e) const;
	bool commands(const Ent &leader, const Ent &e) const;
	bool convertible(int player, const Ent &b) const;
	std::vector<ProductItem> menuOf(const Ent &b) const;
	std::vector<BuildOption> buildMenu(int player) const;
	bool canAttack(const Ent &a, const Ent &b) const;
	int distance(const Ent &a, const Ent &b) const; // células, entre as bases
	int income(int player, int res) const;          // por minuto
	int attackTicks(const Ent &e) const;
	std::vector<Troop> troopsOf(int player, bool retinue) const;

	Ent *spawnUnit(Code c, int player, int cx, int cy);
	Ent *spawnBuilding(Code c, int player, int cx, int cy, bool done, bool turned = false);
	void save(Bytes &out) const;
	bool load(const Rules &rules, const Bytes &in);
	void refit(const Scenario &map); // completa o que a partida salva por uma versão antiga não tem
	u32 checksum() const;

private:
	friend struct Ai;
	struct Node {
		u32 stamp = 0;
		i32 g = 0;
		u32 from = 0;
		bool closed = false;
	};
	Ent *alloc(Kind k);
	void remove(Ent &e);
	void occupy(Ent &e, bool on);
	void blockBase(Ent &e, bool on);
	bool passable(int layer, int cx, int cy) const;
	std::vector<EntId> &layerOf(const Ent &e) { return unit(e).layer == 1 ? onAir : onGround; }
	const std::vector<EntId> &layerOf(const Ent &e) const { return unit(e).layer == 1 ? onAir : onGround; }
	bool freeFor(const Ent &e, int cx, int cy) const;
	bool nearestFree(const Ent &e, int &cx, int &cy, int maxR = 24) const;
	void relabel();
	bool sameRegion(int layer, int ax, int ay, int bx, int by) const;
	/// Caminho até ficar a no máximo `reach` células do retângulo dado.
	bool findPath(Ent &e, int x0, int y0, int x1, int y1, int reach);
	void stopMoving(Ent &e);
	void stepMove(Ent &e);
	bool goTo(Ent &e, int x0, int y0, int x1, int y1, int reach);
	void base(const Ent &e, int &x0, int &y0, int &x1, int &y1) const;

	void giveOrder(Ent &e, const Order &o, bool queued);
	void nextOrder(Ent &e);
	void think(Ent &e);
	void thinkBuilding(Ent &e);
	bool engage(Ent &e, Ent &t);
	EntId findFoe(const Ent &e, int radius) const;
	void beginAttack(Ent &e, Ent &t);
	void strike(Ent &e);
	void hit(EntId from, int owner, Ent &t, int damage, int type, bool crit, u32 abilities);
	int rollDamage(const Ent &a, const Ent &t, bool &crit);
	void hurt(EntId from, int owner, Ent &t, int amount);
	void kill(Ent &t, EntId from, int owner);
	void gainXp(Ent &e, int xp);
	void refresh(Ent &e, bool heal);
	void applyStatus(Ent &t, Status s, int power, int seconds);
	void tickStatus(Ent &e);
	void tickShots();
	void finishItem(Ent &b, QueueItem item);
	void finishBuilding(Ent &b);
	void placeOut(Ent &u, Ent &b);
	void changeOwner(Ent &b, int player);
	void castSpell(Ent &h, const Order &o);
	void recount();
	void updateFog();
	void applyTech(Player &p, const TechDef &t);
	void rebuildBonus(int player);
	void checkVictory();
	void deploy(int player, const PlayerSetup &s);
	void defeat(int player);
	void triumph(int player);
	void runScript();
	bool holds(MapTrigger &t, Script::State &s, int &doer);
	void apply(size_t trigger, size_t effect, int doer);
	void count(int player, int what, u32 key);
	int tally(int side, int what, u32 key) const; // side fora de 0..7 = todos; key 0 = qualquer
	bool near(const Ent &e, int x, int y, int radius) const { return std::max(std::abs(e.cx - x), std::abs(e.cy - y)) <= std::max(1, radius); }
	Ent *reviveHero(int player);
	void cheat(const Cmd &c);
	bool pay(int player, const Cost &c);
	void refund(int player, const Cost &c, int percent);
	void emit(Ev t, const Ent *e = nullptr, int player = -1, Code c = {}, int arg = 0);
	void setAnim(Ent &e, Anim a, bool restart = false);
	void setHeroStats(Ent &e);

	std::vector<u16> gen_;
	std::vector<int> free_;
	std::vector<Node> nodes_;
	u32 stamp_ = 0;
	int pathBudget_ = 0;
	std::array<std::vector<u16>, 2> region_;
	bool regionDirty_ = true;
	bool started_ = false;
	std::vector<std::pair<int, u32>> heap_;
};

/// Oito direções a partir do norte, no sentido horário.
extern const int kDirX[8], kDirY[8];
int dirTo(int dx, int dy);
