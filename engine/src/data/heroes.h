// O herói: raças, classes, habilidades e as 130 magias. Os números vêm de shared/heroes.txt, que o
// aplicativo também lê; os nomes, da cópia do jogador. As regras estão em docs/REGRAS.md.
#pragma once
#include "data/vfs.h"

enum Attr : u8 { kStrength, kDexterity, kIntelligence, kCharisma, kAttrs };

/// A mesma numeração dos itens do jogo ("hero skill"). A última é nossa.
enum SkillId : u8 { skNone, skFerocity, skConstitution, skRegeneration, skRunning, skLore, skEnergy, skRitual, skLeadership, skMerchant,
	skSchools, // as 13 escolas de magia, de 10 a 22
	skArmorer = 23, skWarding, skMagicGuard, skElementGuard, skFireGuard, skColdGuard, skElectricGuard, skScales, skInvulnerable, skThickHide,
	skWeaponmaster, skMightyBlow, skManslayer, skDeathslayer, skDragonslayer, skDaemonslayer, skDwarfslayer, skElfslayer, skOrcslayer, skIgnoreArmor,
	skSmiteGood, skSmiteEvil, skReave, skDemolition, skSerpentslayer, skBeastslayer, skBullslayer, skTrample, skAssassin, skLeech, skVampirism, skShadow,
	skWealth, skQuarrying, skSmelting, skGemcutting, skTrade, skElcor, skLifeRune, skForestRune, skSkyRune, skDeathRune, skArcaneRune, skEngineer,
	skLords, // a moral com cada raça, de 67 a 82 (lordOf)
	skBarbarianKing = 83, skTaming, skUndeadLegion, skGuildmaster, skBrewmaster, skKnightProtector, skGuardianOak,
	skRunicLore, skElementalLore, skMageKing, skMemories, skGate, skPotionmaster, skDragonmaster, skAllSeeingEye, skSlimemaster, skGolemMaster, skGriffonmaster,
	skContamination, skHunterLord, kSkills };

constexpr int kSchools = 13, kSpellsPerSchool = 10, kHeroSkills = 10, kMaxSkill = 99, kMaxGrade = 5;
/// Escola x 10 + a posição dela na escola, a mesma ordem de Spells.txt.
enum Spell : u8 {
	spHealSelf, spCure, spBlessing, spWhiteWard, spHealGroup, spInvigorate, spPurify, spMajorHealing, spLifeWard, spResurrection,
	spQuasit, spCircle, spPhantomSteed, spBlink, spImp, spEyeOfOros, spHomePortal, spSoulharvest, spBanish, spDaemongate,
	spSprite, spGemberry, spEntangle, spShillelagh, spUnicorn, spThorns, spCallLightning, spTreant, spWeather, spElementalism,
	spShadowform, spScare, spDarkness, spAwe, spHorde, spDragonfear, spInvisibility, spCallShadow, spMutate, spTransform,
	spSkeleton, spZombie, spBlackPortal, spWight, spVampirism, spDarkstorm, spStripFlesh, spCallDead, spBoneRing, spChampion,
	spHandOfFlame, spSoulFlame, spCauterize, spResistFire, spRingOfFire, spFirebreath, spBerserker, spPillar, spFireElemental, spArmageddon,
	spCreateItem, spTransmute, spCharm, spStoneGolem, spBrew, spAcquire, spGuardian, spDisjunction, spBronzeGolem, spSpellforge,
	spStoneskin, spGem, spDig, spEarthpower, spResistMagic, spDoomstones, spRuneGuardian, spResistMissile, spRuneItem, spStonecall,
	spHandOfIce, spStorm, spIceArmor, spCalm, spRingOfIce, spFreeze, spWallOfIce, spIceFloe, spFreezeMagic, spIceStorm,
	spMorphCombat, spMorphSpeed, spMorphHealth, spMorphDamage, spMorphTower, spDrainMana, spMorphResources, spIncrease, spWildfire, spChaosPlague,
	spImmunity, spPoisonCloud, spWasp, spAntidote, spVenomTouch, spPoisonGate, spSprayPoison, spNaga, spRot, spKargoth,
	spElementalLore, spDefenseLore, spSeeInvisible, spTelepathy, spExpel, spComprehension, spSage, spMindLeech, spTrueSight, spPsychicBlast,
	spConcentration, spCommand, spEnervate, spExtend, spManaFlow, spCorruption, spDispel, spManaLeech, spEmpower, spDestruction, kSpells };

struct SkillSlot {
	u8 skill = skNone, opens = 1, points = 0;
};
/// Até dez, das que abrem primeiro às que abrem por último.
using SkillSet = std::array<SkillSlot, kHeroSkills>;

struct HeroKind { // o que a raça ou a classe traz
	std::array<i8, kAttrs> attr {};
	std::array<SkillSlot, 5> skills {};
	int life = 200, lifeUp = 3, mana = 10, armor = 5; // só da classe; estes são os de um herói sem classe
};
struct SkillInfo {
	int per = 1, base = 0;
	std::string pt, es, en; // o que faz; # é o valor
};

class HeroBook {
public:
	static const HeroBook &get();
	std::vector<HeroKind> classes;
	std::vector<std::string> ids; // o nome de cada classe em shared/heroes.txt
	std::array<SkillInfo, kSkills> skills;
	std::array<u8, kSpells> mana {};

	const HeroKind &race(char letter) const;
	const HeroKind &cls(int i) const { return i >= 0 && size_t(i) < classes.size() ? classes[size_t(i)] : none_; }
	/// Os atributos e as habilidades de um herói que acaba de nascer.
	std::array<u8, kAttrs> attributes(char race, int cls) const;
	SkillSet skillsOf(char race, int cls) const;
	int valueOf(int skill, int points) const { return points > 0 ? skills[size_t(skill)].per * points + skills[size_t(skill)].base : 0; }

private:
	HeroBook();
	std::vector<std::pair<char, HeroKind>> races_;
	HeroKind none_;
};

inline int pointsIn(const SkillSet &s, int skill)
{
	for (const SkillSlot &k : s)
		if (k.skill == skill) return k.points;
	return 0;
}

/// A habilidade de moral de cada raça, pela ordem de races(); 0 nas dos mods.
int lordOf(int race);

/// Os nomes, na língua da cópia do jogador.
struct HeroNames {
	std::vector<std::string> classes, skills, schools;
	struct SpellText {
		std::string name, desc;
	};
	std::vector<SpellText> spells;
	void load(const Vfs &vfs);
};

/// "67:1,8:3": habilidade e pontos, no arquivo do herói e no match.ini.
std::string writeSkills(const SkillSet &s);
void readSkills(SkillSet &s, const std::string &text);
