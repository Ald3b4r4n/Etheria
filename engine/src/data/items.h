// Os itens do herói (Items.xml) e as missões dos santuários e mausoléus (Quest.xcr), lidos da cópia do
// jogador. Formatos em docs/FORMATOS.md; os poderes viram as contas do Etheria (docs/REGRAS.md).
#pragma once
#include "data/heroes.h"

/// O que os itens e as bênçãos somam ao herói. hbGuard abre sete, a resistência por tipo de dano.
/// A mesma ordem de Bonus, em core/.../campaign/Gear.kt.
enum HeroBonus : u8 { hbCombat, hbDamage, hbArmor, hbLife, hbMana, hbSpeed, hbLifeRegen, hbManaRegen, hbResist, hbMorale, hbCommand, hbAttackSpeed,
	hbSpell, hbVampire, hbCrit, hbView, hbSpellRange, hbThrift, hbNoPoison, hbNoDisease, hbGuard, hbAssassin = hbGuard + 7, hbDiscount, kHeroBonuses };
using HeroBonuses = std::array<i16, kHeroBonuses>;

/// Onde cada item vai: arma, armadura, capa, escudo, dois anéis, cabeça, estandarte, botas e dois amuletos.
constexpr int kWorn = 11;

struct ItemCast { // a magia que o item solta ao acertar um golpe
	u8 spell = 0, chance = 0, grade = 1;
};
struct Powers {
	HeroBonuses bonus {};
	std::vector<SkillSlot> skills; // pontos dados em habilidades do herói
	std::vector<ItemCast> casts;
};

struct ItemDef {
	int id = 0;
	std::string name, desc;
	int row = 0, col = 0;             // na folha Items.bmp
	int value = 0, quality = 0, rarity = 0; // quality: 0 amaldiçoado, 1 menor, 2 médio, 3 maior, 4 artefato, 5 de conjunto
	Powers powers;
};
struct ItemSet {
	std::string name;
	std::vector<i16> items;
	Powers powers;
};

enum class QuestKind : u8 { Bring = 0, Kill = 1, Raze = 2, Convert = 3, KillHero = 5, KillUnit = 6, RazeBuilding = 7, Own = 9 };
struct QuestDef {
	Code house; // BMSH ou BZMA
	int number = 0;
	int limit = 300, rest = 300; // segundos
	Code portrait;
	int names = 0; // de que lista sai o ~NAME~
	QuestKind kind = QuestKind::Kill;
	int amount = 1;
	Code code; // tropa, prédio ou a letra do recurso
	// Recompensa.
	std::array<int, 4> pay {}; // na ordem de Res
	Code leader, troop, tech;
	int leaderXp = 0, troops = 0, troopXp = 0, troopNames = 0, item = 0;
	bool named = false;
	std::string name, offer, now, waiting, done, summary; // now: a oferta quando já dá para cumprir ali mesmo
};

class Loot {
public:
	void load(const Vfs &vfs);
	const ItemDef *item(int id) const { return id > 0 && size_t(id) < byId_.size() && byId_[size_t(id)] >= 0 ? &items[size_t(byId_[size_t(id)])] : nullptr; }
	/// O primeiro espaço em que o item cabe; anéis e amuletos têm dois.
	static int placeOf(const ItemDef &i);
	static int roomOf(int place) { return place == 4 || place == 9 ? 2 : 1; }
	/// O que os itens vestidos somam, com os conjuntos completos.
	Powers total(const std::array<i16, kWorn> &worn) const;
	bool inSet(int id) const;
	/// Um item ao acaso, pela raridade, entre duas qualidades.
	int roll(Rng &rng, int low, int high) const;
	/// Um nome das listas NamingSets do jogo.
	std::string name(int set, Rng &rng) const;

	std::vector<ItemDef> items;
	std::vector<ItemSet> sets;
	std::vector<QuestDef> quests;

private:
	void loadItems(const std::string &xml);
	void loadQuests(const Vfs &vfs, const char *file, Code house, const std::unordered_map<std::string, std::string> &texts);
	std::vector<int> byId_;
	struct Names {
		std::vector<std::pair<int, std::string>> rules;
		std::unordered_map<std::string, std::vector<std::string>> parts;
	};
	std::array<Names, 16> names_;
};
