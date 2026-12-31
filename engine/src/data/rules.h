// Regras do jogo lidas dos arquivos do jogador: unidades (.ARM), prédios (.BUI), as tabelas
// de Army.cfg e Building.cfg e os textos de Help.cfg. Os números saem dos dados, não do código.
#pragma once
#include "data/items.h"
#include "data/sprite.h"

enum Res : u8 { kGold, kMetal, kCrystal, kStone, kResCount };
using Cost = std::array<int, kResCount>;

constexpr int kMaxRaces = 24;
struct RaceInfo {
	char letter;
	std::string name;
	std::string file; // nome nos arquivos de arte ("PowerupsKnight")
	Code hero;        // só nas raças de mods e nas duas em que o Army.cfg não diz de quem é o herói
};
/// As 16 raças do jogo, na ordem da tabela de lados dos cenários, mais as dos mods.
std::vector<RaceInfo> &races();
int raceOf(char letter);

enum Ability : u32 {
	kIgnoreArmor = 1 << 0, kTerror = 1 << 1, kFear = 1 << 2, kAwe = 1 << 3, kChaos = 1 << 4,
	kPoison = 1 << 5, kDisease = 1 << 6, kSplash = 1 << 7, kConverter = 1 << 8, kVampirism = 1 << 9,
	kFastAttack = 1 << 10, kSlowAttack = 1 << 11, kDoubleCrit = 1 << 12, kResistMissile = 1 << 13,
	kBuilder = 1 << 14, kMiner = 1 << 15,
};

/// Bônus de dano "Triple damage vs. X" do texto da unidade.
enum Versus : u8 { kVsNone, kVsBuildings, kVsCavalry, kVsLarge, kVsSmall, kVsHero, kVsEvil, kVsGood, kVsRace };

struct UnitDef {
	Code code;
	Code art; // de quem são os sprites e as vozes; os mods podem emprestar de outra unidade
	std::string name, desc, abilitiesText, targetText;
	int race = -1; // pela letra de raça do Army.cfg; -1 = nenhuma (fera, titã, voador)
	char size = 'M', align = 'N';
	bool infantry = false, cavalry = false, advanced = false, missile = false, general = false, hero = false, titan = false, mechanical = false, ghost = false, dragon = false; // ghost: desenhado meio transparente
	int layer = 0; // 0 terra, 1 ar, 2 flutua (atravessa água)
	int time = 20, combat = 1, speed = 8, resist = 0, life = 10, view = 8, armor = 0;
	int damage = 1, damageType = 0, range = 0, targets = 3; // targets: bit0 terra, bit1 ar
	Cost cost {};
	int xpValue = 1, foot = 1, buildSkill = 0, mana = 0;
	u32 abilities = 0;
	Versus vs = kVsNone;
	int vsRace = -1, vsMul = 1;
	Code projectile;
	u32 cacheRaces = 0;
	AnimSet anims {};
};

constexpr Code kFlag("BMFL"); // a bandeira de cada lado, em Capturar a Bandeira

struct BuildDef {
	Code code;
	Code art;
	std::string name, desc, info, targetText;
	int level = 0; // 0..4 nas cadeias de nível
	int time = 30, combat = 10, armor = 10, life = 500, view = 10, convert = 30;
	int damage = 0, damageType = 0, range = 0;
	Cost cost {};
	int w = 2, h = 2;
	std::array<u16, 16> freeMask {}; // bits ligados = células livres da base
	int armyLimit = 0;
	Code projectile;
	AnimSet anims {};
	int mine = -1, mineLevel = 0; // recurso produzido, 0..2
	bool keep = false, tower = false, wall = false, lair = false, garrison = false;
	bool shop = false, shrine = false, temple = false, eyrie = false; // o templo destruído volta a ser neutro
	bool flag = false; // de Capturar a Bandeira: só se converte
	bool blocks(int x, int y, bool turned = false) const { return turned ? blocks(w - 1 - x, y) : x >= 0 && y >= 0 && x < w && y < h && !(freeMask[size_t(y)] >> x & 1); }
};

enum ItemKind : u8 { kItemUnit, kItemUpgrade, kItemResearch };
struct ProductItem {
	Code code;
	ItemKind kind = kItemUnit;
	int slot = 0;
	bool titan = false;
};
struct ProductList {
	std::vector<ProductItem> items;
	std::vector<Code> requires_;
};
struct BuildOption {
	Code code;
	int keepLevel = 0; // 0 = nenhum castelo exigido
	bool tower = false, wall = false;
};

/// Efeito de uma pesquisa, tirado da frase que a descreve ("+5 Armor for all units").
enum Stat : u8 { kStCombat, kStSpeed, kStArmor, kStDamage, kStRange, kStResist, kStView, kStXp, kStLimit, kStIncome,
	kStMorale, kStRegen, kStProdTime, kStBuildTime, kStBuildLife, kStConvert, kStMulDamage, kStKillXp, kStats };
struct TechEffect {
	Stat stat;
	int value;
	std::vector<bool> units; // por índice de UnitDef; vazio = todas
	bool meleeOnly = false, missileOnly = false;
};
struct TechDef {
	Code code;
	std::string name, desc;
	Cost cost { 100, 100, 0, 0 };
	int time = 60;
	std::vector<TechEffect> effects;
	Code replaces; // PAR1 substitui PAR0
};

/// Exceção de custo/força de uma unidade para uma raça ([RULES]).
struct RaceRule {
	Cost cost { -1, -1, -1, -1 };
	int time = -1;
};

class Rules {
public:
	bool load(const Vfs &vfs);

	std::vector<UnitDef> units;
	std::vector<BuildDef> builds;
	std::vector<TechDef> techs;
	std::unordered_map<Code, int> unitIdx, buildIdx, techIdx;
	Loot loot;

	int unit(Code c) const { return find(unitIdx, c); }
	int build(Code c) const { return find(buildIdx, c); }
	int tech(Code c) const { return find(techIdx, c); }
	std::string nameOf(Code c) const;
	std::string descOf(Code c) const;

	const ProductList *products(Code building, int race) const;
	const std::vector<BuildOption> &options(int race) const { return options_[size_t(race)]; }
	/// O que a raça precisa ter para fazer o item.
	std::vector<Code> dependencies(int race, Code item) const;
	Cost costOf(int race, Code item) const;
	int timeOf(int race, Code item) const;
	Code keepOf(int race, int level = 0) const;
	Code builderOf(int race) const;
	Code heroOf(int race) const;
	Code towerOf(int race) const;
	/// As tropas da raça, das simples às fortes e com os titãs no fim (índices de [units]).
	const std::vector<int> &troopsOf(int race) const { return troops_[size_t(race)]; }
	/// As que quase toda raça treina (elementais, arconte, naga) e as que nenhuma treina (bichos do mapa).
	const std::vector<int> &strays() const { return strays_; }
	/// O que as regras valem, em um número: dois aparelhos só jogam juntos se for o mesmo.
	u64 mark() const;
	std::string error;

private:
	static int find(const std::unordered_map<Code, int> &m, Code c)
	{
		auto it = m.find(c);
		return it == m.end() ? -1 : it->second;
	}
	void loadUnits(const Vfs &vfs);
	void loadBuilds(const Vfs &vfs);
	void loadTables(const Vfs &vfs);
	void loadTechs();
	void loadMods(const Vfs &vfs);
	void readTables(const std::string &cfg);
	void parseEffects(TechDef &t);
	void sortTroops();
	std::vector<bool> whoIs(const std::string &who) const;
	std::string help(Code c, const char *field) const;

	std::unordered_map<std::string, std::string> help_;
	std::unordered_map<u64, ProductList> products_;
	std::unordered_map<u64, std::vector<Code>> deps_;
	std::unordered_map<u64, RaceRule> raceRules_;
	std::array<std::vector<BuildOption>, kMaxRaces> options_;
	std::array<std::vector<int>, kMaxRaces> troops_;
	std::vector<int> strays_;
};
