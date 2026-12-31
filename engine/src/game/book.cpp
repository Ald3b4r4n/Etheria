// O livro de magias e a ficha do herói: classes, habilidades e as 130 magias, com os nomes da cópia do
// jogador. E a cara de cada magia: figura, desenho original e som.
#include "game/game.h"
#include "game/gametext.h"
#include "game/ids.h"

#include <cmath>

namespace {
constexpr Color kAmber = rgb(0xD9B45B), kPale = rgb(0xF0E4C8), kDim = rgb(0xB0A286), kBad = rgb(0xFF7A5A), kGood = rgb(0xA8EE8A);

struct School {
	u32 tile;
	int icon; // em Panel_Icons.bmp
};
const School kSchoolLooks[kSchools] = { { 0x8A7A3C, 23 }, { 0x5A2E8C, 54 }, { 0x2F7A2C, 11 }, { 0x33509E, 44 }, { 0x5C1A24, 25 }, { 0xB0400F, 49 }, { 0x8A5C14, 16 },
	{ 0x5B6068, 26 }, { 0x1F86A8, 8 }, { 0x8E2272, 3 }, { 0x5A8210, 75 }, { 0x1F7470, 29 }, { 0x4338A0, 20 } };

/// A figura de cada magia: o retrato de quem ela chama ("AVBX") ou um símbolo de Panel_Icons.bmp ("23").
const char *const kFaces[kSpells] = {
	"0", "21", "8", "24", "34", "27", "28", "23", "18", "50", // cura
	"AVBX", "BMCP", "27", "22", "AAIM", "AAEY", "30", "AVIX", "14", "AADE", // invocação
	"AASP", "11", "9", "4", "AEDX", "BWBR", "7", "AWJX", "8", "3", // natureza
	"44", "46", "28", "29", "33", "AADR", "43", "AUXX", "22", "42", // ilusão
	"AUIX", "AUBX", "BMBP", "AUJX", "78", "12", "25", "53", "18", "47", // necromancia
	"0", "49", "23", "24", "18", "10", "2", "32", "AAEF", "8", // piromancia
	"19", "3", "28", "AAIX", "21", "5", "BWGC", "12", "AAGX", "16", // alquimia
	"24", "28", "26", "30", "13", "25", "BWGS", "6", "19", "AAEE", // runas
	"0", "12", "24", "8", "18", "22", "BWIC", "3", "13", "7", // gelo
	"2", "27", "23", "95", "32", "22", "3", "20", "49", "53", // caos
	"24", "25", "AAWA", "21", "0", "17", "75", "ALGX", "53", "AKLX", // veneno
	"3", "24", "43", "13", "14", "20", "AHGW", "22", "29", "12", // adivinhação
	"8", "5", "44", "42", "10", "46", "15", "78", "2", "45" }; // arcano

/// O desenho original que combina com cada escola e família, na ordem H A S B C U.
const char *const kSheets[kSchools] = { "126357571257", "656065547069", "180978257820", "120908405236", "254425085141", "340676351543", "126377681537",
	"161675171655", "664474646066", "056170051536", "141973255180", "546169032454", "656170087013" };

/// A magia por trás de cada estado, para as plaquinhas em cima da seleção.
const std::pair<u8, u8> kStatusSpells[] = { { stFury, spBerserker }, { stWard, spWhiteWard }, { stSwift, spInvigorate }, { stSlow, spEntangle }, { stEthereal, spPhantomSteed }, { stResistFire, spResistFire },
	{ stFirebreath, spFirebreath }, { stVampire, spVampirism }, { stVenom, spVenomTouch }, { stMindLeech, spMindLeech }, { stRot, spRot }, { stBlessing, spBlessing }, { stLifeWard, spLifeWard },
	{ stShillelagh, spShillelagh }, { stInvisible, spInvisibility }, { stStoneskin, spStoneskin }, { stResistMagic, spResistMagic }, { stResistMissile, spResistMissile }, { stIceArmor, spIceArmor },
	{ stIceFloe, spIceFloe }, { stImmune, spImmunity }, { stElementalLore, spElementalLore }, { stDefenseLore, spDefenseLore }, { stTrueSee, spSeeInvisible }, { stTelepathy, spTelepathy },
	{ stStudy, spComprehension }, { stCharm, spCharm }, { stSpellforge, spSpellforge }, { stBroken, spDisjunction }, { stDig, spDig }, { stPoisonGate, spPoisonGate }, { stIncrease, spIncrease },
	{ stConcentration, spConcentration }, { stCommand, spCommand }, { stEnervate, spEnervate }, { stExtend, spExtend }, { stManaFlow, spManaFlow }, { stCorruption, spCorruption },
	{ stManaLeech, spManaLeech }, { stEmpower, spEmpower } };

std::string clockOf(int ticks) { return fmt("%d:%02d", ticks / kTicksPerSecond / 60, ticks / kTicksPerSecond % 60); }
} // namespace

const char *spellSheet(int s)
{
	static char code[5] = "EZ00";
	const char kind = World::spellKind(s);
	memcpy(code + 2, kSheets[s / kSpellsPerSchool] + (strchr("HASBCU", kind) - "HASBCU") * 2, 2);
	return code;
}

const char *spellSound(int s)
{
	switch (s) {
	case spArmageddon:
	case spDestruction: return "Boom.wav";
	case spDaemongate:
	case spDragonfear: return "DragonBreath0.wav";
	case spBerserker: return "battle.wav";
	case spAcquire: return "KeepConversion.wav";
	case spEarthpower:
	case spDig:
	case spRuneItem:
	case spCreateItem: return "Build.wav";
	case spBrew: return "DwarvenBrew.wav";
	case spStorm:
	case spDarkstorm:
	case spCallLightning:
	case spWildfire: return "LightningH1.wav";
	case spDoomstones:
	case spStonecall:
	case spStoneGolem:
	case spBronzeGolem: return "Stomp.wav";
	case spScare:
	case spPsychicBlast:
	case spStripFlesh:
	case spRot: return "Scream.wav";
	case spMutate:
	case spTransform: return "Morph.wav";
	default: break;
	}
	const char kind = World::spellKind(s);
	switch (s / kSpellsPerSchool) {
	case 4: return "Skeleton.wav";
	case 5: return kind == 'A' ? "fireball.wav" : "Fire.wav";
	case 8: return kind == 'A' || kind == 'C' ? "Crystallize.wav" : "IceCrit.wav";
	case 10: return kind == 'S' ? "Magic.wav" : "Poison.wav";
	default: return kind == 'H' || kind == 'B' ? "Sparkles.wav" : kind == 'S' ? "Morph.wav" : "Magic.wav";
	}
}

// ---------------------------------------------------------------- nomes

std::string Game::spellName(int s) const { return s >= 0 && size_t(s) < names_.spells.size() ? gameName(names_.spells[size_t(s)].name) : ""; }
std::string Game::skillName(int k) const { return k > 0 && size_t(k) < names_.skills.size() ? gameName(names_.skills[size_t(k)]) : ""; }

std::string Game::skillText(int k, int points) const
{
	if (k >= skSchools && k < skSchools + kSchools) return tr("cada ponto abre a próxima das dez magias; depois, fortalece todas", "each point opens the next of the ten spells, then strengthens them", "cada punto abre el siguiente de los diez hechizos; después, los fortalece");
	const SkillInfo &i = HeroBook::get().skills[size_t(k)];
	std::string t = tr(i.pt.c_str(), i.en.c_str(), i.es.c_str());
	const std::string v = std::to_string(HeroBook::get().valueOf(k, std::max(1, points)));
	for (size_t p = 0; (p = t.find('#', p)) != t.npos; p += v.size()) t.replace(p, 1, v);
	return t;
}

std::string Game::callingName(const HeroSetup &h) const
{
	const std::string race = h.race >= 0 && size_t(h.race) < races().size() ? raceTitle(races()[size_t(h.race)].letter, races()[size_t(h.race)].name) : "";
	if (h.cls < 0 || size_t(h.cls) >= names_.classes.size()) return race;
	return gameName(names_.classes[size_t(h.cls)]) + (race.empty() ? "" : " · " + race);
}

std::string Game::choiceName(int s, int k) const
{
	static const char *const units[] = { "AAEA", "AAEE", "AAEF", "AAEW", "AUXX", "AUMX", "AUGX", "AUAX" };
	switch (s) {
	case spWeather:
		return k == 0 ? tr("Dia de sol", "Clear day", "Día despejado") : k == 1 ? tr("Dia de chuva", "Rainy day", "Día lluvioso") : k == 2 ? tr("Noite limpa", "Clear night", "Noche despejada") : tr("Noite de chuva", "Rainy night", "Noche lluviosa");
	case spElementalism: return rules_.nameOf(units[k]);
	case spChampion: return rules_.nameOf(units[4 + k]);
	default: return k == 0 ? tr("Virar ouro", "Into gold", "En oro") : k == 1 ? tr("Virar metal", "Into metal", "En metal") : k == 2 ? tr("Virar cristal", "Into crystal", "En cristal") : tr("Virar pedra", "Into stone", "En piedra");
	}
}

void Game::drawChoice(int s, int k, Rect r)
{
	static const char *const units[] = { "AAEA", "AAEE", "AAEF", "AAEW", "AUXX", "AUMX", "AUGX", "AUAX" };
	if (s == spElementalism || s == spChampion) return drawIcon(units[(s == spChampion) * 4 + k], r, true);
	if (s == spWeather) {
		r_.gradient(r.x, r.y, r.w, r.h, k < 2 ? rgb(0x6C9CD0) : rgb(0x141C3C), k < 2 ? rgb(0x2E5078) : rgb(0x080A18));
		return drawActionIcon(k == 0 ? 8 : k == 2 ? 28 : 12, r, true);
	}
	r_.gradient(r.x, r.y, r.w, r.h, rgb(0x3A3228), rgb(0x14100C));
	resIcon(k, r.x + r.w * 0.1f, r.y + r.h * 0.1f, r.w * 0.8f);
}

// ---------------------------------------------------------------- figuras

void Game::drawSchool(int school, Rect r, bool enabled)
{
	const School &l = kSchoolLooks[school];
	const Color c = enabled ? rgb(l.tile) : rgb(0x3A3834);
	r_.gradient(r.x, r.y, r.w, r.h, c, { u8(c.r / 4), u8(c.g / 4), u8(c.b / 4) });
	drawActionIcon(l.icon, r, enabled);
}

void Game::drawSpell(int s, Rect r, bool enabled)
{
	const char *face = kFaces[s];
	const Color c = enabled ? rgb(kSchoolLooks[s / kSpellsPerSchool].tile) : rgb(0x3A3834);
	r_.gradient(r.x, r.y, r.w, r.h, c, { u8(c.r / 4), u8(c.g / 4), u8(c.b / 4) });
	if (face[0] < 'A') return drawActionIcon(atoi(face), r, enabled);
	drawIcon(face, r, enabled);
	const float e = std::max(2.f, r.w * 0.05f); // a moldura diz a escola
	r_.rect(r.x, r.y, r.w, e, c), r_.rect(r.x, r.y + r.h - e, r.w, e, c), r_.rect(r.x, r.y, e, r.h, c), r_.rect(r.x + r.w - e, r.y, e, r.h, c);
}

// ---------------------------------------------------------------- conjurar

std::vector<int> Game::knownSpells() const
{
	std::vector<int> out;
	if (const Ent *h = world.get(world.players[size_t(me)].hero))
		for (int s = 0; s < kSpells; s++)
			if (world.spellLevel(*h, s)) out.push_back(s);
	return out;
}

/// Preenche o botão da magia: o que ela faz, quanto custa e por que não dá agora.
void Game::describeSpell(Button &b, int s) const
{
	const Ent *h = world.get(world.players[size_t(me)].hero);
	b.id = bSpell, b.arg = s, b.tipTitle = spellName(s), b.tipText = gameText(names_.spells[size_t(s)].desc);
	if (!h) return void(b.enabled = false);
	const int grade = world.spellGrade(*h, s), price = world.manaCost(*h, s), left = h->spellReady - world.now;
	const bool endless = world.players[size_t(me)].cheats.mana;
	if (!grade) {
		b.enabled = false;
		b.tipText += fmt(tr("\n!Aprende com %d pontos em %s", "\n!Learned with %d points in %s", "\n!Se aprende con %d puntos en %s"), s % kSpellsPerSchool + 1, gameName(names_.schools[size_t(s / kSpellsPerSchool)]).c_str());
		return;
	}
	b.tipText += fmt(tr("\nMana %d   Chance %d%%   Nível %d", "\nMana %d   Chance %d%%   Level %d", "\nManá %d   Probabilidad %d%%   Nivel %d"), price, world.spellChance(*h, s, grade), grade);
	b.enabled = endless || (h->mana >= price && left <= 0);
	if (left > 0 && !endless) b.tipText += fmt(tr("\n!O herói volta a conjurar em %d s", "\n!The hero can cast again in %d s", "\n!El héroe vuelve a conjurar en %d s"), left / kTicksPerSecond + 1);
	else if (!b.enabled) b.tipText += tr("\n!Mana insuficiente", "\n!Not enough mana", "\n!Maná insuficiente");
}

void Game::cast(int s, int choice)
{
	if (choice < 0 && World::choices(s)) {
		choosing_ = s, menu_ = kChoiceMenu, panel_ = kNoPanel;
		if (selection_.size() != 1 || !world.get(selection_[0]) || !world.get(selection_[0])->hero) selectHero(false);
		return;
	}
	Cmd c;
	c.ids = { world.players[size_t(me)].hero };
	c.order.act = Act::Cast, c.order.arg = u8(s), c.order.x = i16(std::max(0, choice));
	issue(c);
	if (menu_ == kChoiceMenu) menu_ = kSpellMenu;
	if (panel_ == kBook) panel_ = kNoPanel;
}

/// Quanto da espera falta, de 0 a 1: é uma só para todas as magias.
float Game::spellWait() const
{
	const Ent *h = world.get(world.players[size_t(me)].hero);
	if (!h || h->spellReady <= world.now || world.players[size_t(me)].cheats.mana) return 0;
	return float(h->spellReady - world.now) / float(std::max(waited_, h->spellReady - world.now));
}

// ---------------------------------------------------------------- o que está valendo

/// Uma plaquinha para cada magia que ainda age em quem está selecionado, com o tempo que falta.
void Game::drawBlessings(const Ent &e, Rect over)
{
	const float c = (s_.touch ? 54 : 42) * S, g = 5 * S;
	float x = over.x + 4 * S;
	const float y = over.y - c - 10 * S;
	for (auto [status, spell] : kStatusSpells) {
		const int left = e.until[status] - world.now;
		if (left <= 0 || x + c > over.x + over.w) continue;
		iconButton({ x, y, c, c }, bAllyTip, 0, true);
		buttons_.back().tipTitle = spellName(spell);
		buttons_.back().tipText = fmt(tr("%s\nAcaba em %s", "%s\nEnds in %s", "%s\nTermina en %s"), gameText(names_.spells[spell].desc).c_str(), clockOf(left).c_str());
		drawSpell(spell, { x + 2 * S, y + 2 * S, c - 4 * S, c - 4 * S }, true);
		const std::string t = left >= secs(60) ? fmt("%d'", left / secs(60)) : std::to_string(left / kTicksPerSecond + 1);
		const float z = 15 * S, w = t_.width(Font::Bold, z, t) + 6 * S;
		r_.rect(x + c - w - 2 * S, y + c - z * 1.25f - 2 * S, w, z * 1.25f, rgb(0, 190));
		t_.draw(Font::Bold, z, x + c - 5 * S, y + c - z * 1.25f - 2 * S, t, left < secs(10) ? kBad : kPale, Align::Right);
		x += c + g;
	}
}

// ---------------------------------------------------------------- o livro

void Game::panelBook(Rect r)
{
	const Ent *h = world.get(world.players[size_t(me)].hero);
	if (!h) {
		t_.draw(Font::Body, 26 * S, r.x + r.w / 2, r.y + r.h * 0.4f, tr("O herói não está em campo.", "The hero is not in the field.", "El héroe no está en el campo."), kDim, Align::Center);
		return;
	}
	const auto open = [&](int k) { return world.schoolOf(*h, k) > 0 || world.players[size_t(me)].heroSetup.omni; };
	if (bookSchool_ < 0) { // abre na escola em que ele é melhor
		bookSchool_ = 0;
		for (int k = 1; k < kSchools; k++)
			if (world.schoolOf(*h, k) > world.schoolOf(*h, bookSchool_)) bookSchool_ = k;
	}
	const float left = 300 * S, rh = (r.h + 6 * S) / float(kSchools);
	for (int k = 0; k < kSchools; k++) {
		const Rect q { r.x, r.y + float(k) * rh, left, rh - 6 * S };
		button(q, bSchool, "", bookSchool_ == k, true, k);
		drawSchool(k, { q.x + 3 * S, q.y + 3 * S, q.h - 6 * S, q.h - 6 * S }, open(k));
		const float z = std::min(25 * S, q.h * 0.5f);
		t_.draw(Font::Bold, z, q.x + q.h + 8 * S, q.y + (q.h - z * 1.2f) / 2, t_.fit(Font::Bold, z, gameName(names_.schools[size_t(k)]), left - q.h - 60 * S), open(k) ? kPale : rgb(0x7A7060));
		if (const int n = world.schoolOf(*h, k)) t_.draw(Font::Bold, z, q.x + q.w - 12 * S, q.y + (q.h - z * 1.2f) / 2, std::to_string(n), kAmber, Align::Right);
	}
	const float x0 = r.x + left + 24 * S, w = (r.x + r.w - x0 - 14 * S) / 2, foot = 34 * S, ch = (r.h - foot) / 5;
	for (int n = 0; n < kSpellsPerSchool; n++) {
		const int s = bookSchool_ * kSpellsPerSchool + n;
		const Rect q { x0 + float(n / 5) * (w + 14 * S), r.y + float(n % 5) * ch, w, ch - 8 * S };
		button(q, bSpell, "", false, true, s);
		Button &b = buttons_.back();
		describeSpell(b, s);
		const std::string why = b.enabled ? "" : b.tipText.substr(std::min(b.tipText.size(), b.tipText.rfind("\n!") + 2));
		const int grade = world.spellGrade(*h, s);
		const float c = std::min(q.h - 8 * S, 92 * S), tx = q.x + c + 14 * S, tw = q.x + q.w - tx - 8 * S;
		drawSpell(s, { q.x + 4 * S, q.y + 4 * S, c, c }, grade > 0);
		if (const float k = grade ? spellWait() : 0; k > 0) r_.rect(q.x + 4 * S, q.y + 4 * S + c * (1 - k), c, c * k, rgb(0, 150));
		const float z = 24 * S, small = 19 * S;
		t_.draw(Font::Bold, z, tx, q.y + 5 * S, t_.fit(Font::Bold, z, b.tipTitle, tw), grade ? kAmber : rgb(0x8A7F68));
		float y = q.y + 5 * S + z * 1.25f;
		const float last = q.y + q.h - small * 1.45f;
		for (const std::string &l : t_.wrap(Font::Body, small, gameText(names_.spells[size_t(s)].desc), tw)) {
			if (y + small > last) break;
			t_.draw(Font::Body, small, tx, y, l, grade ? kPale : rgb(0x7A7060)), y += small * 1.2f;
		}
		if (!grade) t_.draw(Font::Body, small, tx, last, t_.fit(Font::Body, small, why, tw), rgb(0x9A6A50));
		else {
			const int chance = world.spellChance(*h, s, grade);
			float px = tx;
			const auto part = [&](const std::string &t, Color c0) { px += t_.draw(Font::Bold, small, px, last, t, c0) + 16 * S; };
			part(fmt(tr("Mana %d", "Mana %d", "Maná %d"), world.manaCost(*h, s)), h->mana >= world.manaCost(*h, s) ? rgb(0x8CB4FF) : kBad);
			part(fmt("%d%%", chance), chance >= 80 ? kGood : chance >= 50 ? rgb(0xFFE080) : kBad);
			part(fmt(tr("Nível %d", "Level %d", "Nivel %d"), grade), kPale);
		}
		b.tipTitle.clear(); // já está tudo escrito
	}
	t_.draw(Font::Body, 20 * S, x0 + w + 7 * S, r.y + r.h - 26 * S, fmt(tr("Alcance: %d casas em volta do herói. Falhar também gasta mana.", "Range: %d cells around the hero. Failing still spends mana.", "Alcance: %d casillas alrededor del héroe. Fallar también gasta maná."), world.spellRadius(*h)), kDim, Align::Center);
}

// ---------------------------------------------------------------- a ficha

void Game::panelHero(Rect r)
{
	const Player &p = world.players[size_t(me)];
	const Ent *e = world.get(p.hero);
	if (!e) {
		t_.draw(Font::Body, 26 * S, r.x + r.w / 2, r.y + r.h * 0.4f, p.heroBack ? tr("O herói ainda não voltou.", "The hero has not returned yet.", "El héroe aún no ha vuelto.") : tr("Você está sem herói nesta partida.", "You have no hero in this match.", "No tienes héroe en esta partida."), kDim, Align::Center);
		return;
	}
	const HeroSetup &h = p.heroSetup;
	const float ps = 250 * S;
	r_.gradient(r.x, r.y, ps, ps, rgb(0x3A3228), rgb(0x14100C));
	drawHeroFace({ r.x, r.y, ps, ps });
	float y = r.y + ps + 10 * S;
	const auto centered = [&](Font f, float size, const std::string &s, Color c) { t_.draw(f, size, r.x + ps / 2, y, t_.fit(f, size, s, ps + 20 * S), c, Align::Center), y += size * 1.35f; };
	centered(Font::Title, 27 * S, h.name.empty() ? rules_.nameOf(world.codeOf(*e)) : h.name, kAmber);
	centered(Font::Body, 21 * S, callingName(h), kPale);
	centered(Font::Body, 22 * S, fmt(tr("Nível %d", "Level %d", "Nivel %d"), e->level), kPale);
	const int need = world.heroXp(e->level), from = e->level > 1 ? world.heroXp(e->level - 1) : 0;
	bar({ r.x, y, ps, 16 * S }, need > from ? float(e->xp - from) / float(need - from) : 1, rgb(0xE8C040));
	y += 18 * S;
	centered(Font::Body, 19 * S, fmt("%d / %d", e->xp, need), kDim);
	const auto stat = [&](const char *name, const std::string &v) {
		t_.draw(Font::Body, 20 * S, r.x, y, name, kDim), t_.draw(Font::Bold, 20 * S, r.x + ps, y, v, kPale, Align::Right);
		y += 26 * S;
	};
	stat(tr("Vida", "Life", "Vida"), fmt("%d / %d", e->hp, e->maxHp));
	stat(tr("Mana", "Mana", "Maná"), fmt("%d / %d", e->mana, e->maxMana));
	stat(tr("Resistência", "Resistance", "Resistencia"), std::to_string(world.resistOf(*e)));
	stat(tr("Moral das tropas", "Troop morale", "Moral de las tropas"), fmt("%+d", world.moraleOf(me)));
	stat(tr("Raio de comando", "Command radius", "Radio de mando"), std::to_string(world.commandRadius(*e)));
	button({ r.x, r.y + r.h - 56 * S, ps, 56 * S }, bPanel, tr("Livro de magias", "Spellbook", "Libro de hechizos"), false, true, kBook);
	if (e->points > 0 || h.skillPoints > 0) button({ r.x, r.y + r.h - 120 * S, ps, 52 * S }, bSpend, tr("Distribuir por mim", "Spend them for me", "Repartir por mí"), false, true, 100);

	const char *names[] = { tr("Força", "Strength", "Fuerza"), tr("Destreza", "Dexterity", "Destreza"), tr("Inteligência", "Intelligence", "Inteligencia"), tr("Carisma", "Charisma", "Carisma") };
	const char *what[] = { tr("vida, dano, combate", "life, damage, combat", "vida, daño, combate"), tr("armadura, rapidez, conversão", "armour, speed, conversion", "armadura, rapidez, conversión"), tr("mana e chance das magias", "mana and spell chance", "maná y acierto de hechizos"), tr("moral, comando, preços", "morale, command, prices", "moral, mando, precios") };
	const float x0 = r.x + ps + 34 * S, w = r.x + r.w - x0, g = 12 * S, aw = (w - g * 3) / 4;
	y = r.y;
	t_.draw(Font::Bold, 23 * S, x0, y, fmt(tr("Atributos: %d para distribuir", "Attributes: %d to spend", "Atributos: %d por repartir"), e->points), e->points ? rgb(0xFFE080) : kDim);
	y += 36 * S;
	for (int i = 0; i < kAttrs; i++) {
		const Rect q { x0 + float(i) * (aw + g), y, aw, 112 * S };
		r_.rect(q.x, q.y, q.w, q.h, rgb(0, 90));
		t_.draw(Font::Bold, 23 * S, q.x + 10 * S, q.y + 6 * S, names[i], kPale);
		t_.draw(Font::Title, 42 * S, q.x + 10 * S, q.y + 32 * S, std::to_string(e->attr[size_t(i)]), kAmber);
		const float z = std::min(17 * S, 17 * S * (aw - 16 * S) / std::max(1.f, t_.width(Font::Body, 17 * S, what[i])));
		t_.draw(Font::Body, z, q.x + 10 * S, q.y + 86 * S, what[i], kDim);
		button({ q.x + q.w - 62 * S, q.y + 30 * S, 54 * S, 50 * S }, bSpend, "+", e->points > 0, e->points > 0, i);
	}
	y += 126 * S;
	t_.draw(Font::Bold, 23 * S, x0, y, fmt(tr("Habilidades: %d para distribuir", "Skills: %d to spend", "Habilidades: %d por repartir"), h.skillPoints), h.skillPoints ? rgb(0xFFE080) : kDim);
	y += 36 * S;
	const float sw = (w - g) / 2, sh = (r.y + r.h - y + 8 * S) / 5;
	for (int i = 0; i < kHeroSkills; i++) {
		const SkillSlot &k = h.skills[size_t(i)];
		if (!k.skill) continue;
		const Rect q { x0 + float(i / 5) * (sw + g), y + float(i % 5) * sh, sw, sh - 8 * S };
		const bool school = k.skill >= skSchools && k.skill < skSchools + kSchools, shut = e->level < k.opens;
		const int all = p.power[k.skill], more = all - k.points;
		r_.rect(q.x, q.y, q.w, q.h, rgb(0, 90));
		float tx = q.x + 10 * S;
		if (school) {
			const float c = q.h - 12 * S;
			drawSchool(k.skill - skSchools, { q.x + 6 * S, q.y + 6 * S, c, c }, !shut);
			tx += c + 6 * S;
		}
		const float bw = 54 * S, tw = q.x + q.w - tx - bw - 20 * S, z = 22 * S;
		const std::string n = std::to_string(k.points) + (more > 0 ? fmt(" +%d", more) : "");
		const float nw = t_.width(Font::Title, z * 1.15f, n) + 10 * S;
		t_.draw(Font::Bold, z, tx, q.y + 6 * S, t_.fit(Font::Bold, z, skillName(k.skill), tw - nw), shut ? rgb(0x8A7F68) : kPale);
		t_.draw(Font::Title, z * 1.15f, tx + tw, q.y + 4 * S, n, shut ? rgb(0x8A7F68) : kAmber, Align::Right);
		const std::string what2 = shut ? fmt(tr("Abre no nível %d", "Opens at level %d", "Se abre en el nivel %d"), k.opens) : skillText(k.skill, all);
		float ly = q.y + 6 * S + z * 1.3f;
		for (const std::string &l : t_.wrap(Font::Body, 17 * S, what2, tw)) {
			if (ly + 17 * S > q.y + q.h) break;
			t_.draw(Font::Body, 17 * S, tx, ly, l, shut ? rgb(0x9A6A50) : all ? kDim : rgb(0x7A7060)), ly += 20 * S;
		}
		const bool can = h.skillPoints > 0 && !shut && k.points < kMaxSkill;
		button({ q.x + q.w - bw - 8 * S, q.y + (q.h - 48 * S) / 2, bw, 48 * S }, bSpend, "+", can, can, 10 + i);
	}
}
