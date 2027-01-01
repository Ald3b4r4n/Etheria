// A simulação: determinística, em inteiros, 20 passos por segundo. Não conhece tela nem som;
// avisa o que aconteceu por uma lista de eventos.
#pragma once
#include "data/heroes.h"
#include "data/scenario.h"

constexpr int kTicksPerSecond = 20;
constexpr int kMaxPlayers = 8;
constexpr int kNeutral = kMaxPlayers;  // dono das construções sem dono
constexpr int kWild = kMaxPlayers + 1; // feras e bandos do mapa: atacam quem chega perto
constexpr int kOwners = kMaxPlayers + 2;
constexpr int kMaxEnts = 6000;
constexpr int kQueueMax = 6;
constexpr int kMaxHeroLevel = 50;
constexpr int kBag = 12;     // espaços da mochila
constexpr int kMaxGoods = 6; // o que uma loja põe à venda

using EntId = u32; // índice nos 16 bits de baixo, geração nos de cima; 0 = nenhum
inline int secs(int s) { return s * kTicksPerSecond; }

enum class Kind : u8 { None, Unit, Building };
/// Follow com arg 1 é a guarda: acompanha o alvo e luta por ele. Visit: o herói vai a um santuário ou a uma loja.
enum class Act : u8 { Idle, Move, AttackMove, Attack, Hold, Build, Repair, Convert, Enter, Patrol, Follow, Cast, Visit };
/// Como a tropa parada reage ao inimigo.
enum class Mood : u8 { Standard, Coward, Stand, Defensive, Aggressive, Rampant, Scout, kCount };
/// Como o grupo se arruma ao chegar. As linhas ficam de frente para onde ele anda.
enum class Form : u8 { Block, Circle, Wedge, Skirmish, Line, SingleFile, WideLine, Column, kCount };
enum Status : u8 { stAwe, stFear, stTerror, stChaos, stPoison, stDisease, stFrozen, stBurning, stStun, stFury, kFirstStatuses,
	// Das magias, em qualquer tropa.
	stWard = kFirstStatuses, stSwift, stSlow, stEthereal, stResistFire, stFirebreath, stVampire, stVenom, stMindLeech, stRot,
	// Das magias, só no herói que conjurou (ou que sofreu, em stBroken).
	kHeroStatuses, stBlessing = kHeroStatuses, stLifeWard, stShillelagh, stInvisible, stStoneskin, stResistMagic, stResistMissile, stIceArmor, stIceFloe, stImmune,
	stElementalLore, stDefenseLore, stTrueSee, stTelepathy, stStudy, stCharm, stSpellforge, stBroken, stDig, stPoisonGate, stIncrease, stConcentration, stCommand,
	stEnervate, stExtend, stManaFlow, stCorruption, stManaLeech, stEmpower, kStatuses };
/// Os que o dono não quer ter: Calma tira estes dos amigos, Dissipar tira os outros dos inimigos.
inline bool isCurse(int s) { return s < stFury || s == stSlow || s == stRot || s == stBroken; }
constexpr size_t kMostBones = 64; // ossadas lembradas, para as magias que levantam os mortos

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
	i32 spellReady = 0; // quando volta a conjurar
	// Das magias
	std::array<i8, 4> morph {}; // o que Metamorfose somou: combate, velocidade, vida (x5) e dano
	i32 fades = 0;              // some neste passo: ilusões, portais, muros e guardiões
	bool illusion = false;      // fere pela metade e não conta no exército
	// Das ordens de grupo e da produção
	Mood mood = Mood::Standard; // nos prédios, a que passa às tropas que saem
	u8 pace = 0;                // anda no passo do mais lento do grupo (0 = no seu)
	Code loop;                  // prédio que repete esta tropa sem parar
	u8 mend = 0;                // prédio que se conserta sozinho: 1 devagar, 2 depressa
	bool tough = false;         // torre reforçada
	// Santuários, lojas e covis
	EntId home = 0;             // fera: o covil de onde saiu
	i16 carry = 0;              // chefe: o item que leva; santuário: a missão que oferece, mais 1
	i32 rest = 0;               // santuário fechado, covil descansando ou mina vazia, até este passo
	i32 owed = 0;               // fração do custo do conserto
	std::vector<i16> goods;     // loja: o que tem à venda; 0 = vendido
};

/// Onde alguém caiu: o que Ressurreição e Chamar os Mortos levantam.
struct Bones {
	Code code;
	u8 owner = kNeutral;
	i16 cx = 0, cy = 0;
	i32 xp = 0, until = 0;
};

/// Um baú no chão, como no original: até quatro itens, que o herói encostado nele troca com o que veste e com a mochila.
/// Vazio, continua ali, aberto.
struct Chest {
	i16 cx = 0, cy = 0;
	std::array<i16, 4> items {};
	bool empty() const { return !items[0] && !items[1] && !items[2] && !items[3]; }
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
	Scene, Sound, Blast, // dos gatilhos do cenário; arg = gatilho * 4 + efeito (Blast: o desenho, mais 4 se o gatilho se repete)
	Impact, // o projétil chegou; code = o desenho dele, arg = tipo de dano, mais 16 se acerta em volta
	Quest,  // arg = QuestNews; ent = o santuário
	Shop,   // o herói chegou à loja ent
	Found,  // o herói pegou o item arg; arg < 0: poção
	Chest,  // um baú caiu no chão
	Drink,  // o herói tomou a poção arg
	Bag,    // não coube: a mochila está cheia
	Gift,   // recebeu arg de cada vez do aliado
	Fizzle, // a magia arg falhou
	Vanish, // o que era de magia se desfez
	Struck }; // a magia arg acertou ent
/// Nos três do meio para o fim, arg traz também o número da missão: o que aconteceu | (número + 1) << 8.
enum QuestNews : u8 { qnOffer, qnClosed, qnBusy, qnWaiting, qnTaken, qnReady, qnDone, qnLost, qnRefused, qnLearned };
struct Event {
	Ev type;
	EntId ent = 0;
	i32 x = 0, y = 0;
	Code code;
	int player = -1, arg = 0;
};

enum class Ctl : u8 { Closed, Human, Ai };
enum PotionId : u8 { kHealing, kEnergy, kPotions };
/// O que o herói leva: números dos itens (0 = vazio).
struct Pack {
	std::array<i16, kWorn> worn {};
	std::array<i16, kBag> bag {};
	std::array<u8, kPotions> potions { 4, 0 };
};
struct HeroSetup {
	std::string name;
	int level = 1, xp = 0;
	int race = -1, cls = -1; // race: -1 = a do exército; cls: -1 = nenhuma
	std::array<u8, kAttrs> attr {}; // tudo zero = os da raça e da classe
	int points = 0;
	SkillSet skills {}; // vazio = as da raça e da classe
	int skillPoints = 0;
	bool omni = false; // trapaça: todas as magias
	HeroBonuses bonus {}; // o que não vem dos itens vestidos (as bênçãos da campanha)
	SkillSet gifts {};    // o mesmo, em pontos de habilidade
	Pack pack;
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
enum class Goal : u8 { Standard, Pitched, Assassins, Raze, KillArmies, Fortress, RazeFest, SlugFest, King, Merchants, Horde, Titans, Flags };
enum Ban : u8 { banDragons = 1, banEyries = 2, banTitans = 4, banTowers = 8, banWalls = 16, banKeeps = 32 };
/// As opções da batalha avulsa.
struct Options {
	bool quests = true;       // santuários e mausoléus dão missões
	bool chests = true;       // baús espalhados
	u8 maxKeep = 4;           // nível mais alto do castelo, 0..4
	u8 bans = 0;
	bool toughTowers = false; // toda torre é reforçada
	bool startTowers = false, toughStart = false; // mapa sorteado: cada lado começa com torres
	bool weather = false;     // o tempo muda sozinho
	bool aiQuits = true;      // a máquina sem saída se rende
	i32 target = 2500;        // Mercadores: quanto juntar de cada recurso
};
struct GameSetup {
	std::array<PlayerSetup, kMaxPlayers> players;
	int resources = 500; // de cada recurso, no começo
	bool heroes = true, explored = false;
	bool wild = true;     // feras e bandos do mapa
	bool scripted = false; // campanha: cada lado no seu lugar e gatilhos do cenário valendo
	bool castles = true;
	bool fog = true; // falso: o que já foi visto continua à vista das pessoas
	Goal goal = Goal::Standard;
	Options options;
	u32 seed = 1;
};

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
	Options options;
	i32 weatherAt = 0;            // quando o tempo vira de novo
	std::vector<Tally> picked;    // o que a pessoa tem selecionado e a janela aberta, para o tutorial
	i16 arrowX = -1, arrowY = -1; // para onde a seta do tutorial aponta
};

struct Cheats {
	bool instant = false, god = false, oneHit = false, reveal = false, freeArmy = false, freeCost = false, allTech = false, mana = false;
};

struct AiState {
	i32 nextThink = 0, nextWave = 0, waveSize = 6;
	bool attacking = false;
	i16 lastFailX = -1, lastFailY = -1;
};

/// A missão que o herói aceitou.
struct Quest {
	EntId house = 0;
	i16 index = -1; // em Loot::quests
	i32 ends = 0, count = 0;
	std::string leader; // o ~NAME~ do texto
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
	HeroBonuses gear {}; // heroSetup.bonus com os itens vestidos
	std::array<i16, kSkills> power {}; // pontos em cada habilidade, com os dos itens
	i16 gem = 0, lesson = 0; // chance a mais na próxima magia; experiência das tropas novas, da Telepatia
	i16 boost = 0;           // pontos a mais na escola boon
	u8 boon = 0, sight = 0;  // sight: visão a mais, para sempre
	Quest quest;

	i32 markup = 0;      // quanto as lojas cobram a mais, em %
	int quests = 0;
};

enum class CmdType : u8 { Order, Produce, CancelItem, Rally, Demolish, Spend, Cheat, Eject, Trade, Resign, Flag,
	Mood, Loop, Mend, Give, Pack, Quest, Note,
	Seat }; // da sala, em rede: arg 1 passa o lado à máquina, 0 devolve à pessoa
/// O que o Cmd de Pack faz, em arg; x e y dizem com qual item.
enum PackAct : u8 { paWear, paTakeOff, paDrop, paDrink, paBuy, paSell, paBuyPotion, paMove }; // paMove: do espaço x para o y; o baú é o da célula da ordem
/// Os espaços dos itens, num número só: vestido, mochila, vitrine da loja, poções e baú.
enum PackSlot { kSlotWorn = 0, kSlotBag = 100, kSlotGood = 200, kSlotPotion = 300, kSlotChest = 400 };
enum CheatId : u8 { chResources, chInstant, chGod, chOneHit, chReveal, chFreeArmy, chFreeCost, chAllTech, chMana, chHeroLevel, chSpawn, chHeal, chKill,
	chConvert, chWin, chLose, chPassiveAi, chSpells, chPoints, chCount };
struct Cmd {
	CmdType type = CmdType::Order;
	u8 player = 0;
	Order order;
	std::vector<EntId> ids;
	Code code;
	int arg = 0, x = 0, y = 0;
	bool queued = false;
	Form form = Form::Block;
	u8 turn = 0;          // formação girada, em oitavos de volta
	bool together = true; // o grupo anda no passo do mais lento
};

enum class Why : u8 { Ok, NeedsBuilding, NeedsResources, NeedsArmy, QueueFull, Done, Busy, NoPlace, Banned };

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
	std::vector<Chest> chests;
	std::vector<Bones> bones;
	i32 manaStill = 0; // até quando ninguém recupera mana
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
	int heroBonus(const Ent &e, int what) const { return e.hero && e.owner < kNeutral ? players[e.owner].gear[size_t(what)] : 0; }
	/// Pontos do jogador numa habilidade do herói dele e quanto ela vale.
	int skill(int player, int id) const { return player < kNeutral ? players[size_t(player)].power[size_t(id)] : 0; }
	int skillValue(int player, int id) const { return HeroBook::get().valueOf(id, skill(player, id)); }
	int heroSkill(const Ent &e, int id) const { return e.hero ? skillValue(e.owner, id) : 0; }
	int moraleOf(int player) const;                       // do herói sobre as tropas que comanda
	int schoolOf(const Ent &h, int school) const;         // pontos na escola, de 0 a 12
	int spellLevel(const Ent &h, int spell) const;        // 0 = não sabe
	int spellChance(const Ent &h, int spell, int grade) const;
	int spellGrade(const Ent &h, int spell) const;        // o nível em que sai: o maior com metade da chance ou mais
	int manaCost(const Ent &h, int spell) const;
	int spellRadius(const Ent &h) const;                  // células
	static int choices(int spell);                        // quantas opções a magia pergunta; 0 = nenhuma
	/// H cura, A ataque, S invocação, B reforço, C maldição e U o resto.
	static char spellKind(int spell);
	/// Onde o jogador vê a tropa inimiga: a invisível só aparece para quem enxerga o que não se vê.
	bool unseen(int player, const Ent &e) const;
	Cost costOf(int player, Code item) const; // com os descontos do herói
	int tradeRate(int player) const;          // quanto rende cada 100, em %; 0 = não troca
	int trainingXp(int player, const UnitDef &u) const;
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
	int soak(const Ent &t, int damage, int type) const; // o que as proteções por tipo de dano deixam passar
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
	/// Ergue construções: os construtores da raça e o herói. Torre e muro são só dos construtores.
	bool raises(const Ent &e, Code building = {}) const;
	int buildSkill(const Ent &e) const; // quanto a obra anda por passo, com ele dentro
	bool convertible(int player, const Ent &b) const;
	bool banned(Code c) const; // as regras da partida proíbem
	std::vector<ProductItem> menuOf(const Ent &b) const;
	std::vector<BuildOption> buildMenu(int player) const;
	bool canAttack(const Ent &a, const Ent &b) const;
	int distance(const Ent &a, const Ent &b) const; // células, entre as bases
	int income(int player, int res) const;          // por minuto
	int attackTicks(const Ent &e) const;
	std::vector<Troop> troopsOf(int player, bool retinue) const;
	const Loot &loot() const { return rules->loot; }
	const Options &options() const { return script.options; }
	/// A missão que o santuário oferece agora, ou a que o jogador já aceitou.
	const QuestDef *offerOf(const Ent &house) const { return house.carry > 0 && size_t(house.carry) <= loot().quests.size() ? &loot().quests[size_t(house.carry - 1)] : nullptr; }
	const QuestDef *questOf(int player) const { const int i = players[size_t(player)].quest.index; return i >= 0 && size_t(i) < loot().quests.size() ? &loot().quests[size_t(i)] : nullptr; }
	bool questMet(int player, const QuestDef &q) const;
	/// O nome de quem oferece a missão naquele santuário (o ~NAME~ do texto).
	std::string hostOf(const Ent &house) const;
	int priceOf(int player, int item) const; // em ouro
	int potionPrice(int player) const { return kPotionPrice * (100 + players[size_t(player)].markup) / 100; }
	int resaleOf(int item) const;
	static constexpr int kPotionPrice = 75;
	/// O herói está encostado nesta loja?
	const Ent *shopOf(int player) const;
	/// O herói está encostado neste baú?
	bool reaches(int player, const Chest &c) const;
	/// O item pode ficar neste espaço (vestido, na mochila ou no baú)?
	bool fitsSlot(int item, int slot) const;
	/// O que a gente guardada numa torre soma a ela.
	struct Crew { int combat = 0, speed = 0, damage = 0, range = 0; };
	Crew crewOf(const Ent &tower) const;
	int goodsOf(int player) const; // Mercadores: o menor dos quatro recursos
	bool isFlag(const Ent &e) const { return e.kind == Kind::Building && build(e).flag; }
	/// Capturar a Bandeira: quantas são do time do jogador e quantas há no mapa.
	std::pair<int, int> flagsOf(int player) const;

	void feat(int player, QuestKind kind, Code code, int victim); // o que o lado fez, para a missão dele
	Ent *spawnUnit(Code c, int player, int cx, int cy);
	Ent *spawnBuilding(Code c, int player, int cx, int cy, bool done, bool turned = false);
	void save(Bytes &out) const;
	bool load(const Rules &rules, const Bytes &in);
	bool sound() const; // os números de uma partida que veio de fora estão todos no lugar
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
	void roam(Ent &e);
	void nextOrder(Ent &e);
	void think(Ent &e);
	void thinkBuilding(Ent &e);
	bool engage(Ent &e, Ent &t);
	EntId findFoe(const Ent &e, int radius) const;
	void beginAttack(Ent &e, Ent &t);
	void strike(Ent &e);
	void hit(EntId from, int owner, Ent &t, int damage, int type, bool crit, u32 abilities, bool struck = false); // struck: foi um golpe, não uma magia
	void itemMagic(EntId hero);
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
	void converted(Ent &b, int player);
	void castSpell(Ent &h, const Order &o);
	void work(Ent &h, int spell, int grade, int choice); // o efeito da magia
	void endMagic(Ent &e);  // o que era de magia se desfaz
	bool reshape(Ent &e, Code into);
	bool teleport(Ent &e, int x, int y);
	void season(Ent &e, int xp); // experiência que a tropa ganha ao nascer
	void aim(Ent &h, int spell, int grade, int choice); // conjura sem pagar: a do livro e a dos itens
	Ent *conjure(Code c, int player, int cx, int cy, int seconds); // prédio de magia, no encaixe mais próximo
	void recount();
	void updateFog();
	void applyTech(Player &p, const TechDef &t);
	void rebuildBonus(int player);
	void checkVictory();
	void deploy(int player, const PlayerSetup &s);
	void raiseFlag(int player);
	void defeat(int player);
	void triumph(int player);
	void runScript();
	bool holds(MapTrigger &t, Script::State &s, int &doer);
	void apply(size_t trigger, size_t effect, int doer);
	void count(int player, int what, u32 key);
	int tally(int side, int what, u32 key) const; // side fora de 0..7 = todos; key 0 = qualquer
	bool near(const Ent &e, int x, int y, int radius) const { return std::max(std::abs(e.cx - x), std::abs(e.cy - y)) <= std::max(1, radius); }
	Ent *reviveHero(int player);
	// Itens, missões, lojas e covis (loot.cpp)
	void dress(int player);
	bool take(int player, int item, bool wear); // guarda o item no corpo ou na mochila
	void pickUp(Ent &hero);
	void dropChest(int cx, int cy, std::vector<i16> items);
	i16 treasure(int low, int high, int luck);
	void pack(const Cmd &c);
	void visit(Ent &hero, Ent &house);
	bool questFits(int player, const QuestDef &q) const;
	void answer(int player, EntId house, bool yes);
	void reward(int player, Ent &house);
	void tickQuests();
	void stockShop(Ent &shop);
	void thinkLair(Ent &lair, bool raided);
	void lairFell(const Ent &lair, int owner);
	void scatter(const Scenario &map, bool scripted);
	void learnSomething(int player);
	bool advance(int player, int slot);
	void prepareHero(int player, bool fights);
	int callingOf(char race);
	void promote();
	void growHero(int player); // a máquina gasta os pontos do herói dela
	void weather();
	void wealth();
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
