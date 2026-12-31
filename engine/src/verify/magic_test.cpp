// Classes, habilidades e as 130 magias, uma por uma. Uso: magic_test <pasta do jogo>
#include "sim/world.h"

#include <set>

int main(int argc, char **argv)
{
	Vfs vfs;
	if (argc < 2 || !vfs.open(argv[1])) return printf("vfs: %s\n", vfs.error.c_str()), 1;
	Rules rules;
	if (!rules.load(vfs)) return printf("regras: %s\n", rules.error.c_str()), 1;
	int bad = 0;
	auto check = [&](const char *what, bool ok) { printf("%-68s %s\n", what, ok ? "ok" : "FALHOU"), bad += !ok; };

	// A tabela e os nomes.
	const HeroBook &book = HeroBook::get();
	HeroNames names;
	names.load(vfs);
	check("28 classes, com nome na copia do jogador", book.classes.size() == 28 && names.classes[0] == "Warrior" && names.classes[27] == "Sage");
	check("101 habilidades, com nome", names.skills.size() == kSkills && names.skills[1] == "Ferocity" && names.skills[14] == "Necromancy" && names.skills[101] == "Contamination");
	int empty = 0;
	for (int i = 0; i < kSpells; i++) empty += !book.mana[size_t(i)] || names.spells[size_t(i)].name[0] == '#' || names.spells[size_t(i)].desc.empty();
	check("130 magias com mana, nome e descricao", !empty && names.spells[spSkeleton].name == "Raise Skeleton" && names.spells[spDestruction].name == "Destruction");
	int texts = 0;
	for (int i = 1; i < kSkills; i++) texts += (i >= skSchools && i < skSchools + kSchools) || (!book.skills[size_t(i)].pt.empty() && !book.skills[size_t(i)].es.empty() && !book.skills[size_t(i)].en.empty());
	check("toda habilidade diz o que faz nas tres linguas", texts == kSkills - 1);
	{
		const SkillSet s = book.skillsOf('U', int(std::find(book.ids.begin(), book.ids.end(), "necromancer") - book.ids.begin()));
		check("necromante morto-vivo: a escola repetida abre no nivel 1", pointsIn(s, skSchools + 4) == 5 && std::any_of(s.begin(), s.end(), [](const SkillSlot &k) { return k.skill == skSchools + 4 && k.opens == 1; }));
		const auto a = book.attributes('U', 20);
		check("e os atributos somam raca e classe", a[kIntelligence] == 9 && a[kCharisma] == 1 && a[kStrength] == 5);
	}

	Scenario map;
	if (!loadScenario(vfs, "THE HILL.SCN", map)) return printf("mapa ilegivel\n"), 1;
	GameSetup g;
	for (int i = 0; i < 2; i++) {
		PlayerSetup &p = g.players[size_t(i)];
		p.ctl = Ctl::Human, p.race = 0, p.team = i, p.color = i;
	}
	g.wild = false, g.options.quests = g.options.chests = false;
	g.players[0].hero.cls = 0, g.players[0].hero.skillPoints = 3, g.players[0].hero.points = 2;
	World w;
	if (!w.start(rules, map, g)) return printf("partida\n"), 1;
	Player &me = w.players[0];
	const EntId hero = me.hero;
	auto H = [&]() -> Ent & { return *w.get(hero); };
	auto say = [&](CmdType t, int arg, int x = 0) {
		Cmd c;
		c.type = t, c.arg = arg, c.x = x;
		w.command(c);
	};
	{ // guerreiro cavaleiro: 5 + raça + classe
		check("guerreiro: atributos, vida e mana do original", H().attr[kStrength] == 7 && H().attr[kDexterity] == 4 && H().attr[kIntelligence] == 3 && H().attr[kCharisma] == 6 && H().maxHp == 240 + 3 * 7 && H().maxMana == 5 + 3 * 3);
		check("combate 4 + forca + 3 por ponto de Ferocidade", w.combatOf(H()) == 4 + 7 + 3 * 3);
		const auto slot = [&](int skill) { return int(std::find_if(me.heroSetup.skills.begin(), me.heroSetup.skills.end(), [&](const SkillSlot &k) { return k.skill == skill; }) - me.heroSetup.skills.begin()); };
		const int life = H().maxHp;
		say(CmdType::Spend, 10 + slot(skConstitution));
		check("ponto em Constituicao: 10 de vida", H().maxHp == life + 10 && me.heroSetup.skillPoints == 2);
		say(CmdType::Spend, 10 + slot(skWeaponmaster));
		check("habilidade fechada nao aceita ponto", me.power[skWeaponmaster] == 2 && me.heroSetup.skillPoints == 2);
		say(CmdType::Spend, kStrength);
		check("ponto em forca", H().attr[kStrength] == 8 && H().points == 1 && H().maxHp == life + 13);
		const int morale = w.moraleOf(0);
		say(CmdType::Spend, 10 + slot(skLords));
		check("Senhor dos Cavaleiros soma 2 de moral", w.moraleOf(0) == morale + 2);
		const Cost full = rules.costOf(0, "AHKX");
		check("sem comerciar, o preco quase nao muda", w.costOf(0, "AHKX")[kMetal] >= full[kMetal] * 95 / 100);
		me.power[skMerchant] = 50;
		check("mercador compra pela metade", w.costOf(0, "AHKX")[kMetal] <= full[kMetal] / 2 + 1);
		me.power[skMerchant] = 0, me.power[skWealth] = 30;
		const int gold = me.res[kGold];
		for (int i = 0; i < 60 * kTicksPerSecond; i++) w.tick();
		check("Riqueza: 30 de ouro por minuto", me.res[kGold] >= gold + 29 && me.res[kGold] <= gold + 31);
		me.power[skWealth] = 0, me.power[skTrade] = 5;
		me.res = { 500, 0, 0, 0 };
		Cmd t;
		t.type = CmdType::Trade, t.x = kGold, t.y = kMetal;
		w.command(t);
		check("Comercio troca a 60%", me.res[kMetal] == 60 && me.res[kGold] == 400);
		me.power[skTrade] = 0;
		const int before = w.spawnUnit("ADIX", 0, H().cx, H().cy)->xp;
		me.power[skBrewmaster] = 5;
		check("Mestre cervejeiro: anoes comecam com mais experiencia", w.spawnUnit("ADIX", 0, H().cx, H().cy)->xp == before + 20);
		me.power[skBrewmaster] = 0;
		check("subir de nivel da um ponto de cada", [&] {
			const int a = H().points, k = me.heroSetup.skillPoints, l = H().level;
			say(CmdType::Cheat, chHeroLevel);
			return H().points - a == H().level - l && me.heroSetup.skillPoints - k == H().level - l && H().level > l;
		}());
	}

	// As magias: uma partida nova para cada uma, com um necromante de tudo.
	auto fresh = [&](int points) {
		w.start(rules, map, g);
		for (int s = 0; s < kSchools; s++) w.players[0].power[size_t(skSchools + s)] = i16(points);
		Ent &h = *w.get(w.players[0].hero);
		h.attr[kIntelligence] = 60, h.attr[kCharisma] = 20;
		h.maxMana = h.mana = 500;
	};
	auto find = [&](Code c, int owner) {
		int n = 0;
		for (int i : w.alive) n += w.ents[size_t(i)].owner == owner && w.codeOf(w.ents[size_t(i)]) == c;
		return n;
	};
	auto put = [&](Code c, int owner, int dx, int dy) -> Ent * {
		Ent &h = *w.get(w.players[0].hero);
		if (rules.unit(c) >= 0) return w.spawnUnit(c, owner, h.cx + dx, h.cy + dy);
		for (int r = 0; r < 9; r++)
			for (int y = -r; y <= r; y++)
				for (int x = -r; x <= r; x++)
					if (std::max(std::abs(x), std::abs(y)) == r && w.fits(c, h.cx + dx + x, h.cy + dy + y, -1)) return w.spawnBuilding(c, owner, h.cx + dx + x, h.cy + dy + y, true);
		return nullptr;
	};
	std::vector<Event> seen;
	auto cast = [&](int spell, int choice = 0) {
		Ent &h = *w.get(w.players[0].hero);
		h.spellReady = 0;
		const int mana = h.mana;
		Cmd c;
		c.ids = { h.id }, c.order.act = Act::Cast, c.order.arg = u8(spell), c.order.x = i16(choice);
		w.command(c);
		seen.clear();
		for (int i = 0; i < 2; i++) w.tick(), seen.insert(seen.end(), w.events.begin(), w.events.end());
		return w.get(w.players[0].hero)->mana < mana;
	};
	fresh(5);
	check("com 5 pontos sabe cinco magias da escola", w.spellLevel(*w.get(me.hero), 4) == 1 && w.spellLevel(*w.get(me.hero), 5) == 0);
	fresh(13);
	check("com 13, as tres primeiras saem no nivel 2", w.spellLevel(*w.get(me.hero), 2) == 2 && w.spellLevel(*w.get(me.hero), 3) == 1);
	w.get(me.hero)->attr[kIntelligence] = 5;
	check("com pouca chance, conjura no nivel 1", w.spellChance(*w.get(me.hero), 0, 2) == 15 && w.spellGrade(*w.get(me.hero), 0) == 1);
	fresh(0);
	check("sem a escola nao conjura", !cast(spSkeleton) && !find("AUIX", 0));
	say(CmdType::Cheat, chSpells, 1);
	check("trapaca: todas as magias no nivel 3", cast(spSkeleton) && find("AUIX", 0) == 4);

	int wrong = 0;
	const auto test = [&](int s, const char *what, auto &&before, auto &&after, int choice = 0) {
		fresh(15); // nível 2 nas cinco primeiras, 1 nas outras
		const auto kept = before();
		const bool ok = cast(s, choice) && after(kept);
		if (!ok) printf("  %3d %-18s %s: FALHOU\n", s, names.spells[size_t(s)].name.c_str(), what), wrong++;
	};
	int tested = 0;
	std::vector<bool> did(kSpells);
	auto T = [&](int s, const char *what, auto &&before, auto &&after, int choice = 0) { tested++, did[size_t(s)] = true, test(s, what, before, after, choice); };
	auto none = [] { return 0; };
	auto hs = [&](Status st) { return [&, st](int) { return w.has(*w.get(w.players[0].hero), st); }; };
	auto brings = [&](const char *c, int n) { return [&, c, n](int) { return find(c, 0) == n; }; };
	// Um amigo ferido e um inimigo com vida de sobra, os dois perto.
	auto pal = [&](Code c = "AHKX") { Ent *u = put(c, 0, 2, 0); u->hp = 5; return u->id; };
	auto foe = [&](Code c = "AHKX", int d = -2) { Ent *u = put(c, 1, d, 1); u->hp = u->maxHp = 3000; return u->id; };
	auto fst = [&](Status st) { return [&, st](EntId f) { return w.has(*w.get(f), st); }; };
	auto hurtBy = [&](EntId f) { return !w.get(f) || w.get(f)->hp < 3000; };

	auto wounded = [&] { Ent &h = *w.get(w.players[0].hero); h.hp = 10; return 0; };
	auto healed = [&](int) { return w.get(w.players[0].hero)->hp > 10; };
	T(spHealSelf, "cura o heroi", wounded, healed);
	T(spCure, "tira a doenca", [&] { const EntId p = pal(); w.get(p)->until[stDisease] = 99999; return p; }, [&](EntId p) { return !w.has(*w.get(p), stDisease) && w.get(p)->hp > 5; });
	T(spBlessing, "mais moral", [&] { return w.moraleOf(0); }, [&](int m) { return w.moraleOf(0) == m + 5; });
	T(spWhiteWard, "protege do medo", [&] { return pal(); }, fst(stWard));
	T(spHealGroup, "cura o grupo", [&] { return pal(); }, [&](EntId p) { return w.get(p)->hp > 5; });
	T(spInvigorate, "acelera", [&] { return pal(); }, fst(stSwift));
	T(spPurify, "fere os maus e traz o sol", [&] { w.script.night = 99999; return foe("AUIX"); }, [&](EntId f) { return hurtBy(f) && !w.night(); });
	T(spMajorHealing, "cura muito", [&] { return pal(); }, [&](EntId p) { return w.get(p)->hp > 30; });
	T(spLifeWard, "segura a morte uma vez", none, [&](int) {
		Cmd c;
		w.players[1].cheats.oneHit = true;
		Ent *e = put("AHGX", 1, 1, 0);
		e->level = 20;
		const EntId h = w.players[0].hero;
		int lowest = 1 << 20;
		for (int i = 0; i < 200 && w.get(h) && w.has(*w.get(h), stLifeWard); i++) w.tick(), lowest = w.get(h) ? w.get(h)->hp : 0;
		return lowest > 0 && lowest < 1000 && w.get(h);
	});
	T(spResurrection, "levanta o que caiu", [&] {
		const EntId p = put("AHDX", 0, 2, 2)->id;
		Cmd c;
		c.type = CmdType::Demolish, c.ids = { p };
		w.command(c);
		return find("AHDX", 0);
	}, [&](int n) { return find("AHDX", 0) == n + 1; });
	T(spQuasit, "traz quasits", none, brings("AVBX", 2));
	T(spCircle, "circulo no chao", none, brings("BMCP", 1));
	T(spPhantomSteed, "cavalaria eterea", [&] { return pal("AHFX"); }, fst(stEthereal));
	T(spBlink, "muda de lugar", [&] { Ent &h = *w.get(w.players[0].hero); return h.cx * 1000 + h.cy; }, [&](int was) { Ent &h = *w.get(w.players[0].hero); return h.cx * 1000 + h.cy != was; });
	T(spImp, "traz um imp", none, brings("AAIM", 1));
	T(spEyeOfOros, "olhos que somem", none, [&](int) {
		const int n = find("AAEY", 0);
		for (int i = 0; i < secs(65); i++) w.tick();
		return n == 2 && !find("AAEY", 0);
	});
	T(spHomePortal, "volta ao castelo", [&] { Ent *h = w.get(w.players[0].hero); (void)h; return 0; }, [&](int) { Ent &h = *w.get(w.players[0].hero); return std::abs(h.cx - w.players[0].startX) < 6 && std::abs(h.cy - w.players[0].startY) < 6; });
	T(spSoulharvest, "traz sucubos", none, brings("AVIX", 1));
	T(spBanish, "bane demonios", [&] { return foe("AVBX"); }, [&](EntId f) { for (int i = 0; i < 6 && w.get(f); i++) cast(spBanish); return !w.get(f); });
	T(spDaemongate, "traz um demonio", none, brings("AADE", 1));
	T(spSprite, "traz uma fada", none, brings("AASP", 1));
	T(spGemberry, "cura o heroi", wounded, healed);
	T(spEntangle, "prende", [&] { return foe(); }, [&](EntId f) { for (int i = 0; i < 6 && !w.has(*w.get(f), stSlow); i++) cast(spEntangle); return w.has(*w.get(f), stSlow); });
	T(spShillelagh, "mais combate", [&] { return w.combatOf(*w.get(w.players[0].hero)); }, [&](int c) { return w.combatOf(*w.get(w.players[0].hero)) == c + 8; });
	T(spUnicorn, "traz um unicornio", none, brings("AEDX", 1));
	T(spThorns, "muro de espinhos", none, [&](int) { return find("BWBR", 0) >= 2; });
	T(spCallLightning, "raios", [&] { return foe(); }, hurtBy);
	T(spTreant, "traz um ent", none, brings("AWJX", 1));
	T(spWeather, "noite com chuva", none, [&](int) { return w.night() && w.now < w.script.rain; }, 3);
	T(spElementalism, "o elemental escolhido", none, brings("AAEW", 1), 3);
	T(spShadowform, "etereo", none, hs(stEthereal));
	T(spScare, "medo", [&] { return foe(); }, [&](EntId f) { for (int i = 0; i < 6 && !w.has(*w.get(f), stFear); i++) cast(spScare); return w.has(*w.get(f), stFear); });
	T(spDarkness, "anoitece", none, [&](int) { return w.night(); });
	T(spAwe, "assombro", [&] { return foe(); }, [&](EntId f) { for (int i = 0; i < 6 && !w.has(*w.get(f), stAwe); i++) cast(spAwe); return w.has(*w.get(f), stAwe); });
	T(spHorde, "horda de ilusoes que nao conta no exercito", [&] { w.tick(); return find("AHKX", 0); }, [&](int n) {
		int phantom = 0;
		for (int i : w.alive) phantom += w.ents[size_t(i)].illusion;
		for (int i = 0; i < 12; i++) w.tick();
		return find("AHKX", 0) == n + 8 && phantom == 8 && w.players[0].armies <= 3;
	});
	T(spDragonfear, "dragao de mentira", none, [&](int) { return find("AADR", 0) + find("AADW", 0) + find("AADB", 0) + find("AADG", 0) == 1; });
	T(spInvisibility, "o inimigo nao ve", none, [&](int) { return w.unseen(1, *w.get(w.players[0].hero)) && !w.unseen(0, *w.get(w.players[0].hero)) == false; });
	T(spCallShadow, "traz uma sombra", none, brings("AUXX", 1));
	T(spMutate, "vira bicho", [&] { return foe(); }, [&](EntId f) { for (int i = 0; i < 6 && w.unit(*w.get(f)).damage; i++) cast(spMutate); return !w.unit(*w.get(f)).damage && w.get(f)->owner == 1; });
	T(spTransform, "vira algo mais forte", [&] { return pal(); }, [&](EntId p) { return w.unit(*w.get(p)).code != Code("AHKX") || w.get(p)->xp > 0; });
	T(spSkeleton, "levanta esqueletos", none, brings("AUIX", 3));
	T(spZombie, "levanta zumbis", none, brings("AUBX", 2));
	T(spBlackPortal, "portal fortalece os mortos-vivos", none, [&](int) { cast(spWight); int xp = 0; for (int i : w.alive) if (w.codeOf(w.ents[size_t(i)]) == Code("AUJX")) xp = w.ents[size_t(i)].xp; return find("BMBP", 0) == 1 && xp >= 60; });
	T(spWight, "levanta um wight", none, brings("AUJX", 1));
	T(spVampirism, "tropas vampiras", [&] { return pal(); }, fst(stVampire));
	T(spDarkstorm, "noite e chuva", none, [&](int) { return w.night() && w.now < w.script.rain; });
	T(spStripFlesh, "vira esqueleto", [&] { return foe(); }, [&](EntId f) { for (int i = 0; i < 6 && w.codeOf(*w.get(f)) != Code("AUIX"); i++) cast(spStripFlesh); return w.codeOf(*w.get(f)) == Code("AUIX"); });
	T(spCallDead, "ossadas viram esqueletos", [&] {
		std::vector<EntId> ids;
		for (int i = 0; i < 4; i++) ids.push_back(put("AHKX", 1, 3, i)->id);
		Cmd c;
		c.type = CmdType::Cheat, c.arg = chKill, c.ids = ids;
		w.command(c);
		return 0;
	}, brings("AUIX", 4));
	T(spBoneRing, "anel de gelo", [&] { return foe(); }, hurtBy);
	T(spChampion, "o campeao escolhido", none, brings("AUGX", 1), 2);
	T(spHandOfFlame, "fogo em todos", [&] { return foe("AHKX", -6); }, hurtBy);
	T(spSoulFlame, "experiencia", [&] { return pal(); }, [&](EntId p) { return w.get(p)->xp >= 10; });
	T(spCauterize, "cura", [&] { return pal(); }, [&](EntId p) { return w.get(p)->hp > 5; });
	T(spResistFire, "resiste ao fogo", [&] { return pal(); }, fst(stResistFire));
	T(spRingOfFire, "so quem esta colado", [&] { foe("AHKX", -8); return foe(); }, [&](EntId f) { int hit = 0; for (int i : w.alive) hit += w.ents[size_t(i)].owner == 1 && w.ents[size_t(i)].maxHp == 3000 && w.ents[size_t(i)].hp < 3000; return hurtBy(f) && hit == 1; });
	T(spFirebreath, "atira fogo", [&] { return pal(); }, [&](EntId p) { return w.rangeOf(*w.get(p)) == 5 && w.typeOf(*w.get(p)) == 3; });
	T(spBerserker, "furia em chamas", [&] { return pal(); }, [&](EntId p) { return w.has(*w.get(p), stFury) && w.has(*w.get(p), stBurning); });
	T(spPillar, "um so inimigo", [&] { foe("AHKX", -3); return foe(); }, [&](EntId) { int hit = 0; for (int i : w.alive) hit += w.ents[size_t(i)].owner == 1 && w.ents[size_t(i)].maxHp == 3000 && w.ents[size_t(i)].hp < 3000; return hit == 1; });
	T(spFireElemental, "traz fogo", none, brings("AAEF", 1));
	T(spArmageddon, "tropas e construcoes", [&] { Ent *b = put("BPFL", 1, 6, 0); b->hp = b->maxHp = 3000; return b->id; }, hurtBy);
	auto goods = [&] { int n = 0; for (int i : w.players[0].heroSetup.pack.worn) n += i > 0; for (int i : w.players[0].heroSetup.pack.bag) n += i > 0; return n; };
	T(spCreateItem, "um item", goods, [&](int n) { return goods() == n + 1; });
	T(spTransmute, "troca recursos", [&] { w.players[0].res = { 400, 0, 0, 0 }; return 0; }, [&](int) { return w.players[0].res[kCrystal] == 300 * 60 / 100 && w.players[0].res[kGold] == 100; }, kCrystal);
	T(spCharm, "desconto", [&] { return w.costOf(0, "AHDX")[0]; }, [&](int c) { return w.costOf(0, "AHDX")[0] < c; });
	T(spStoneGolem, "golem de pedra", none, brings("AAIX", 1));
	T(spBrew, "pocoes", [&] { return int(w.players[0].heroSetup.pack.potions[0]); }, [&](int n) { return w.players[0].heroSetup.pack.potions[0] == n + 2; });
	T(spAcquire, "toma as minas", [&] { return put("BABA", kNeutral, 4, 3)->id; }, [&](EntId b) { return w.get(b)->owner == (w.build(*w.get(b)).mine >= 0 ? 0 : kNeutral); });
	T(spGuardian, "guardiao", none, [&](int) { return find("BWGC", 0) + find("BWGS", 0) == 1; });
	// O herói inimigo, trazido para perto.
	auto rival = [&]() -> Ent & {
		Ent &r = *w.get(w.players[1].hero), &h = *w.get(w.players[0].hero);
		w.onGround[w.at(r.cx, r.cy)] = 0;
		for (int x = 2; x < 6; x++)
			if (const size_t c = w.at(h.cx + x, h.cy); !w.onGround[c] && !w.building[c] && w.ground[c] == kFree) {
				r.cx = i16(h.cx + x), r.cy = h.cy;
				break;
			}
		r.x = r.px = (r.cx * kCellW + kCellW / 2) << 8, r.y = r.py = (r.cy * kCellH + kCellH / 2) << 8;
		w.onGround[w.at(r.cx, r.cy)] = r.id;
		return r;
	};
	T(spDisjunction, "cala os itens do inimigo", [&] { w.players[1].gear[hbCombat] = 9; return rival().id; }, [&](EntId r) { return w.has(*w.get(r), stBroken) && !w.players[1].gear[hbCombat]; });
	T(spBronzeGolem, "golem de bronze", none, brings("AAGX", 1));
	T(spSpellforge, "dobra os itens", [&] { for (const ItemDef &i : rules.loot.items) if (i.powers.bonus[hbCombat] > 0 && Loot::placeOf(i) == 0) { w.players[0].heroSetup.pack.worn[0] = i16(i.id); return int(i.powers.bonus[hbCombat]); } return 0; }, [&](int v) { return v > 0 && w.players[0].gear[hbCombat] == 2 * v; });
	T(spStoneskin, "mais armadura", [&] { return w.armorOf(*w.get(w.players[0].hero)); }, [&](int a) { return w.armorOf(*w.get(w.players[0].hero)) == a + 10; });
	T(spGem, "chance na proxima", none, [&](int) { return w.players[0].gem == 30; });
	T(spDig, "obra depressa", none, hs(stDig));
	T(spEarthpower, "conserta", [&] { Ent *b = put("BPFL", 0, 5, 0); b->hp = 10; return b->id; }, [&](EntId b) { return w.get(b)->hp >= 200; });
	T(spResistMagic, "resiste a magia", none, [&](int) { return w.soak(*w.get(w.players[0].hero), 100, 4) == 20; });
	T(spDoomstones, "pedras", [&] { return foe(); }, hurtBy);
	T(spRuneGuardian, "guardiao", none, [&](int) { return find("BWGC", 0) == 1; });
	T(spResistMissile, "flechas nao ferem", none, hs(stResistMissile));
	T(spRuneItem, "um item", goods, [&](int n) { return goods() == n + 1; });
	T(spStonecall, "elemental da terra", none, brings("AAEE", 1));
	T(spHandOfIce, "gelo em todos", [&] { return foe("AHKX", -6); }, hurtBy);
	T(spStorm, "chuva", none, [&](int) { return w.now < w.script.rain; });
	T(spIceArmor, "armadura de gelo", [&] { return w.armorOf(*w.get(w.players[0].hero)); }, [&](int a) { return w.armorOf(*w.get(w.players[0].hero)) == a + 5; });
	T(spCalm, "acalma", [&] { const EntId p = pal(); w.get(p)->until[stTerror] = 99999; return p; }, [&](EntId p) { return !w.has(*w.get(p), stTerror); });
	T(spRingOfIce, "anel de gelo", [&] { return foe(); }, hurtBy);
	T(spFreeze, "atrasa", [&] { return foe(); }, [&](EntId f) { for (int i = 0; i < 6 && !w.has(*w.get(f), stSlow); i++) cast(spFreeze); return w.has(*w.get(f), stSlow); });
	T(spWallOfIce, "muro de gelo", none, [&](int) { return find("BWIC", 0) >= 2; });
	T(spIceFloe, "atira gelo", none, [&](int) { return w.rangeOf(*w.get(w.players[0].hero)) == 6 && w.typeOf(*w.get(w.players[0].hero)) == 1; });
	T(spFreezeMagic, "ninguem recupera mana", none, [&](int) { return w.manaStill > w.now + secs(50); });
	T(spIceStorm, "tempestade", [&] { return foe(); }, hurtBy);
	for (int k = 0; k < 4; k++) T(spMorphCombat + k, "muda ao acaso", [&] { return pal(); }, [&, k](EntId p) { bool any = w.get(p)->morph[size_t(k)] != 0; for (int i = 0; i < 6 && !any; i++) cast(spMorphCombat + k), any = w.get(p)->morph[size_t(k)] != 0; return any; });
	T(spMorphTower, "muda a torre", [&] { return put(rules.towerOf(0), 0, 4, 4)->id; }, [&](EntId b) { bool any = false; for (i8 v : w.get(b)->morph) any |= v != 0; return any; });
	T(spDrainMana, "leva o mana", [&] { Ent &r = rival(); r.mana = 10; return r.id; }, [&](EntId r) { return w.get(r)->mana == 0; });
	T(spMorphResources, "troca recursos", [&] { w.players[0].res = { 400, 0, 0, 0 }; return 0; }, [&](int) { return w.players[0].res[kStone] >= 90; }, kStone);
	T(spIncrease, "mais uma escola", none, [&](int) { return w.schoolOf(*w.get(w.players[0].hero), w.players[0].boon) == 15 + w.players[0].boost && w.players[0].boost > 0; });
	T(spWildfire, "raio negro", [&] { return foe(); }, hurtBy);
	T(spChaosPlague, "corta a vida", [&] { return foe(); }, [&](EntId f) { return w.get(f)->hp <= 1600; });
	T(spImmunity, "imune", none, hs(stImmune));
	T(spPoisonCloud, "veneno", [&] { return foe(); }, [&](EntId f) { for (int i = 0; i < 6 && !w.has(*w.get(f), stPoison); i++) cast(spPoisonCloud); return w.has(*w.get(f), stPoison); });
	T(spWasp, "vespas", none, brings("AAWA", 2));
	T(spAntidote, "antidoto", [&] { const EntId p = pal(); w.get(p)->until[stPoison] = 99999; return p; }, [&](EntId p) { return !w.has(*w.get(p), stPoison); });
	T(spVenomTouch, "golpes venenosos", [&] { return pal(); }, fst(stVenom));
	T(spPoisonGate, "envenena os que o inimigo chama", none, hs(stPoisonGate));
	T(spSprayPoison, "flechas venenosas", [&] { return foe(); }, hurtBy);
	T(spNaga, "naga", none, brings("ALGX", 1));
	T(spRot, "podridao", [&] { return foe(); }, [&](EntId f) { for (int i = 0; i < 8 && !w.has(*w.get(f), stRot); i++) cast(spRot); return w.has(*w.get(f), stRot); });
	T(spKargoth, "oito e oito", none, [&](int) { return find("AKLX", 0) == 8 && find("AKKX", 0) == 8; });
	T(spElementalLore, "mais resistencia", [&] { return w.resistOf(*w.get(w.players[0].hero)); }, [&](int r) { return w.resistOf(*w.get(w.players[0].hero)) == r + 10; });
	T(spDefenseLore, "mais armadura", [&] { return w.armorOf(*w.get(w.players[0].hero)); }, [&](int a) { return w.armorOf(*w.get(w.players[0].hero)) == a + 10; });
	T(spSeeInvisible, "ve o invisivel", [&] { w.get(w.players[1].hero)->until[stInvisible] = 99999; return w.unseen(0, *w.get(w.players[1].hero)); }, [&](bool was) { return was && !w.unseen(0, *w.get(w.players[1].hero)); });
	T(spTelepathy, "tropas novas aprendem", none, [&](int) { return w.players[0].lesson == 20 && w.has(*w.get(w.players[0].hero), stTelepathy); });
	T(spExpel, "bane elementais", [&] { return foe("AAEF"); }, [&](EntId f) { for (int i = 0; i < 6 && w.get(f); i++) cast(spExpel); return !w.get(f); });
	T(spComprehension, "pesquisa pela metade", [&] { return w.costOf(0, "PTRA")[0]; }, [&](int c) { return w.costOf(0, "PTRA")[0] <= c / 2 + 1; });
	T(spSage, "um mago", none, [&](int) { return find("AHGW", 0) + find("AHGR", 0) + find("AHGB", 0) == 1; });
	T(spMindLeech, "rouba experiencia", [&] { return pal(); }, fst(stMindLeech));
	T(spTrueSight, "ve mais longe", [&] { return w.viewOf(*w.get(w.players[0].hero)); }, [&](int v) { return w.viewOf(*w.get(w.players[0].hero)) > v; });
	T(spPsychicBlast, "atordoa", [&] { return foe(); }, [&](EntId f) { for (int i = 0; i < 8 && !w.has(*w.get(f), stStun); i++) cast(spPsychicBlast); return w.has(*w.get(f), stStun); });
	T(spConcentration, "mais chance", [&] { w.get(w.players[0].hero)->attr[kIntelligence] = 20; return 0; }, hs(stConcentration));
	T(spCommand, "raio maior", [&] { return w.spellRadius(*w.get(w.players[0].hero)); }, [&](int r) { return w.spellRadius(*w.get(w.players[0].hero)) == r * 125 / 100; });
	T(spEnervate, "mana depressa", none, hs(stEnervate));
	T(spExtend, "dobra a duracao", none, [&](int) { cast(spStoneskin); return w.get(w.players[0].hero)->until[stStoneskin] > w.now + secs(200); });
	T(spManaFlow, "mana mais barato", [&] { return w.manaCost(*w.get(w.players[0].hero), spKargoth); }, [&](int c) { return w.manaCost(*w.get(w.players[0].hero), spKargoth) == c * 75 / 100; });
	T(spCorruption, "corrompe", none, hs(stCorruption));
	T(spDispel, "tira a magia do inimigo", [&] { const EntId f = foe(); w.get(f)->until[stFury] = 99999; return f; }, [&](EntId f) { return !w.has(*w.get(f), stFury); });
	T(spManaLeech, "bebe mana", none, hs(stManaLeech));
	T(spEmpower, "mais forca", none, [&](int) { cast(spGem); return w.players[0].gem == 45; });
	T(spDestruction, "fere todos, amigos e inimigos", [&] { const EntId p = pal(); w.get(p)->hp = w.get(p)->maxHp = 3000; return p; }, hurtBy);
	check("as 130 magias fazem o que dizem", !wrong && std::all_of(did.begin(), did.end(), [](bool b) { return b; }));
	printf("magias testadas: %d\n", tested);

	{ // salvar e carregar no meio dos efeitos
		fresh(30);
		cast(spHorde), cast(spCircle), cast(spStoneskin), cast(spTelepathy);
		Bytes saved;
		w.save(saved);
		World v;
		const bool ok = v.load(rules, saved);
		for (int i = 0; ok && i < 400; i++) w.tick(), v.tick();
		check("a partida salva continua igual, com as magias no ar", ok && v.checksum() == w.checksum() && v.players[0].lesson == w.players[0].lesson && v.players[0].heroSetup.cls == 0);
	}
	{ // a máquina escolhe classe, gasta os pontos e conjura
		GameSetup a = g;
		a.players[0].ctl = a.players[1].ctl = Ctl::Ai;
		a.players[0].level = a.players[1].level = 3, a.players[0].race = raceOf('U'), a.players[1].race = raceOf('E');
		a.players[0].hero = a.players[1].hero = {};
		a.players[0].hero.level = a.players[1].hero.level = 12;
		int casts = 0, classes = 0;
		std::set<int> kinds;
		for (u32 seed = 1; seed <= 3; seed++) {
			a.seed = seed;
			w.start(rules, map, a);
			classes += w.players[0].heroSetup.cls >= 0 && w.players[1].heroSetup.cls >= 0 && !w.players[0].heroSetup.skillPoints && !w.get(w.players[0].hero)->points;
			for (int i = 0; i < secs(600) && w.winner < 0; i++) {
				w.tick();
				for (const Event &e : w.events) if (e.type == Ev::Cast) casts++, kinds.insert(e.arg);
			}
		}
		printf("a maquina conjurou %d vezes, %zu magias diferentes\n", casts, kinds.size());
		check("a maquina escolhe classe e conjura", classes == 3 && casts > 20 && kinds.size() > 4);
	}
	return bad != 0;
}
