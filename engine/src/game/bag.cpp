// O que o herói carrega e com quem ele fala: inventário, lojas, missões dos santuários, baús e aliados.
#include "game/game.h"
#include "game/gametext.h"
#include "game/ids.h"

#include <SDL.h>
#include <cmath>

namespace {
constexpr Color kAmber = rgb(0xD9B45B), kPale = rgb(0xF0E4C8), kDim = rgb(0xB0A286), kEdge = rgb(0x7D6538), kBad = rgb(0xFF7A5A), kGood = rgb(0xA8EE8A);

Color qualityColor(int quality)
{
	static constexpr u32 all[] = { 0xE06050, 0xC8C0B0, 0x78B8F0, 0xC090F8, 0xFFC040, 0x58DCA8 };
	return rgb(all[std::clamp(quality, 0, 5)]);
}
const char *qualityName(int quality)
{
	switch (quality) {
	case 0: return tr("amaldiçoado", "cursed", "maldito");
	case 1: return tr("simples", "minor", "simple");
	case 2: return tr("bom", "medium", "bueno");
	case 3: return tr("excelente", "major", "excelente");
	case 4: return tr("artefato", "artifact", "artefacto");
	default: return tr("de conjunto", "set item", "de conjunto");
	}
}
const char *placeName(int place)
{
	switch (place) {
	case 0: return tr("Arma", "Weapon", "Arma");
	case 1: return tr("Armadura", "Armour", "Armadura");
	case 2: return tr("Manto", "Cloak", "Manto");
	case 3: return tr("Escudo", "Shield", "Escudo");
	case 4:
	case 5: return tr("Anel", "Ring", "Anillo");
	case 6: return tr("Cabeça", "Head", "Cabeza");
	case 7: return tr("Estandarte", "Banner", "Estandarte");
	case 8: return tr("Botas", "Boots", "Botas");
	default: return tr("Amuleto", "Trinket", "Amuleto");
	}
}
const char *potionName(int p) { return p == kHealing ? tr("Poção de cura", "Healing potion", "Poción de curación") : tr("Poção de mana", "Mana potion", "Poción de maná"); }
const char *potionText(int p)
{
	return p == kHealing ? tr("Devolve ao herói 20% da vida, e pelo menos 50 pontos.\nTecla H", "Restores 20% of the hero's life, and at least 50 points.\nH key", "Devuelve al héroe el 20% de la vida, y al menos 50 puntos.\nTecla H")
						 : tr("Devolve ao herói 20% da mana, e pelo menos 30 pontos.\nTecla M", "Restores 20% of the hero's mana, and at least 30 points.\nM key", "Devuelve al héroe el 20% del maná, y al menos 30 puntos.\nTecla M");
}
const char *resourceName(int r)
{
	switch (r) {
	case 0: return tr("ouro", "gold", "oro");
	case 1: return tr("metal", "metal", "metal");
	case 2: return tr("cristal", "crystal", "cristal");
	default: return tr("pedra", "stone", "piedra");
	}
}
std::string bonusText(int k, int v)
{
	const std::string n = fmt("%+d", v);
	auto with = [&](const char *t) { return n + t; };
	switch (k) {
	case hbCombat: return with(tr(" de combate", " combat", " de combate"));
	case hbDamage: return with(tr(" de dano", " damage", " de daño"));
	case hbArmor: return with(tr(" de armadura", " armour", " de armadura"));
	case hbLife: return with(tr(" de vida", " life", " de vida"));
	case hbMana: return with(tr(" de mana", " mana", " de maná"));
	case hbSpeed: return with(tr(" de velocidade", " speed", " de velocidad"));
	case hbLifeRegen: return with(tr("% de regeneração de vida", "% life regeneration", "% de regeneración de vida"));
	case hbManaRegen: return with(tr("% de regeneração de mana", "% mana regeneration", "% de regeneración de maná"));
	case hbResist: return with(tr(" de resistência", " resistance", " de resistencia"));
	case hbMorale: return with(tr(" de moral das tropas", " troop morale", " de moral de las tropas"));
	case hbCommand: return with(tr(" no raio de comando", " command radius", " al radio de mando"));
	case hbAttackSpeed: return with(tr("0% de rapidez no ataque", "0% attack speed", "0% de rapidez de ataque"));
	case hbSpell: return with(tr("% de chance das magias", "% spell chance", "% de acierto de hechizos"));
	case hbAssassin: return with(tr("% de chance de matar na hora", "% chance to kill outright", "% de matar al instante"));
	case hbDiscount: return with(tr(" de comércio", " trading", " de comercio"));
	case hbVampire: return fmt(tr("Vida roubada a cada golpe (%+d)", "Steals life with each hit (%+d)", "Roba vida en cada golpe (%+d)"), v);
	case hbCrit: return with(tr("% de golpe forte", "% strong hit", "% de golpe fuerte"));
	case hbView: return with(tr(" de visão para todos", " vision for everyone", " de visión para todos"));
	case hbSpellRange: return with(tr("% de alcance das magias", "% spell range", "% de alcance de hechizos"));
	case hbThrift: return fmt("%+d", -v) + tr("% no custo das magias", "% spell cost", "% en el coste de hechizos");
	case hbNoPoison: return tr("Imune a veneno", "Immune to poison", "Inmune al veneno");
	case hbNoDisease: return tr("Imune a doença", "Immune to disease", "Inmune a la enfermedad");
	case hbGuard: return with(tr("% contra perfuração", "% against piercing", "% contra perforación"));
	case hbGuard + 1: return with(tr("% contra gelo", "% against cold", "% contra hielo"));
	case hbGuard + 2: return with(tr("% contra raios", "% against electricity", "% contra rayos"));
	case hbGuard + 3: return with(tr("% contra fogo", "% against fire", "% contra fuego"));
	case hbGuard + 4: return with(tr("% contra magia", "% against magic", "% contra magia"));
	case hbGuard + 5: return with(tr("% contra esmagamento", "% against crushing", "% contra aplastamiento"));
	default: return with(tr("% contra corte", "% against slashing", "% contra corte"));
	}
}
std::string bonusList(const HeroBonuses &b)
{
	std::string s;
	for (int i = 0; i < kHeroBonuses; i++)
		if (b[size_t(i)]) s += (s.empty() ? "" : " · ") + bonusText(i, b[size_t(i)]);
	return s;
}
std::string clockOf(int ticks) { return fmt("%d:%02d", ticks / kTicksPerSecond / 60, ticks / kTicksPerSecond % 60); }
} // namespace

// ---------------------------------------------------------------- itens

int Game::itemAt(int slot) const
{
	const Pack &k = world.players[size_t(me)].heroSetup.pack;
	if (slot >= kSlotChest) {
		const Chest *c = box();
		return c && size_t(slot - kSlotChest) < c->items.size() ? c->items[size_t(slot - kSlotChest)] : 0;
	}
	if (slot >= kSlotPotion || slot < 0) return 0;
	if (slot >= kSlotGood) {
		const Ent *shop = world.shopOf(me);
		return shop && size_t(slot - kSlotGood) < shop->goods.size() ? shop->goods[size_t(slot - kSlotGood)] : 0;
	}
	if (slot >= kSlotBag) return slot - kSlotBag < kBag ? k.bag[size_t(slot - kSlotBag)] : 0;
	return slot < kWorn ? k.worn[size_t(slot)] : 0;
}

std::string Game::powerList(const Powers &p) const
{
	std::string s = bonusList(p.bonus);
	const auto add = [&](const std::string &t) { s += (s.empty() ? "" : " · ") + t; };
	for (const SkillSlot &k : p.skills) add(fmt("%+d ", k.points) + skillName(k.skill));
	for (const ItemCast &c : p.casts) add(fmt(tr("%d%% de conjurar %s ao acertar", "%d%% to cast %s on a hit", "%d%% de conjurar %s al golpear"), c.chance, spellName(c.spell).c_str()));
	return s;
}

std::string Game::itemText(int id) const
{
	const ItemDef *d = rules_.loot.item(id);
	if (!d) return "";
	const std::string b = powerList(d->powers);
	return b.empty() ? d->desc : b;
}

void Game::drawItem(int id, Rect r, Color tint)
{
	const ItemDef *d = rules_.loot.item(id);
	const Art::Pic p = d ? art_->picture("Items.bmp") : Art::Pic {};
	if (!p.tex) return;
	// Anéis, coroas, elmos, botas e amuletos ocupam só a parte de cima da célula.
	const bool low = d->row == 5 || d->row == 6 || d->row == 7 || d->row == 9 || d->row == 10;
	const float sw = 68, sh = low ? 68 : 108, k = std::min(r.w / sw, r.h / sh), w = sw * k, h = sh * k;
	const float u = float((d->col + 1) * 70 + 1) / float(p.w), v = float(d->row * 110 + 1) / float(p.h);
	r_.rect(r.x, r.y, r.w, r.h, rgb(0));
	r_.image(p.tex, r.x + (r.w - w) / 2, r.y + (r.h - h) / 2, w, h, tint, u, v, u + sw / float(p.w), v + sh / float(p.h));
}

void Game::drawBagIcon(Rect r)
{
	const Art::Pic p = art_->picture("Items.bmp");
	if (!p.tex) return drawActionIcon(19, r, true);
	const float m = r.w * 0.06f, row = 2 * 110; // a armadura pequena da primeira coluna
	r_.image(p.tex, r.x + m, r.y + m, r.w - m * 2, r.h - m * 2, {}, 1 / float(p.w), (row + 1) / float(p.h), 49 / float(p.w), (row + 49) / float(p.h));
}

void Game::drawPotion(int potion, Rect r, bool enabled)
{
	static const char *const files[][2] = { { "PotionLifeEmpty.png", "PotionLife.png" }, { "PotionManaEmpty.png", "PotionMana.png" } };
	const Art::Pic p = art_->picture(files[potion == kEnergy][enabled], true, false);
	const float d = std::min(r.w, r.h), cx = r.x + r.w / 2, cy = r.y + r.h / 2;
	if (enabled) r_.glow(cx, cy + d * 0.14f, d * 0.55f, d * 0.46f, potion == kEnergy ? rgb(0x3878FF, 90) : rgb(0xFF3828, 90));
	r_.image(p.tex, cx - d / 2, cy - d / 2, d, d, enabled ? Color {} : rgb(0xFFFFFF, 190));
}

void Game::itemSlot(Rect r, int slot, int item, const std::string &label, int price, const char *hollow)
{
	const ItemDef *d = rules_.loot.item(item);
	const float text = 19 * S, foot = price || !label.empty() ? text * 1.35f : 0;
	Rect box { r.x, r.y, r.w, r.h - foot };
	const int potion = slot >= kSlotPotion && slot < kSlotChest ? slot - kSlotPotion : -1;
	iconButton(box, bSlot, slot, true, slot_ == slot);
	const float e = 3 * S;
	if (d) r_.rect(box.x + e, box.y + box.h - e * 2, box.w - e * 2, e, qualityColor(d->quality));
	const Rect in { box.x + e * 2, box.y + e * 2, box.w - e * 4, box.h - e * 5 };
	if (d) {
		drawItem(item, in);
		buttons_.back().tipTitle = d->name, buttons_.back().tipText = itemText(item);
	} else if (potion >= 0) {
		drawPotion(potion, in);
		buttons_.back().tipTitle = potionName(potion), buttons_.back().tipText = potionText(potion);
	} else if (hollow) {
		const float z = std::min(18 * S, 18 * S * (in.w - 4 * S) / std::max(1.f, t_.width(Font::Body, 18 * S, hollow)));
		t_.draw(Font::Body, z, box.x + box.w / 2, box.y + box.h / 2 - z * 0.7f, hollow, rgb(0x6E6450), Align::Center);
	}
	if (goesTo(slot_, slot)) { // em verde, onde o item escolhido pode ficar
		const float w = 3 * S;
		const Color green = rgb(0x6CF06C, u8(190 + 60 * std::sin(real_ * 5)));
		r_.rect(box.x, box.y, box.w, box.h, rgb(0x50E050, 46));
		r_.rect(box.x, box.y, box.w, w, green), r_.rect(box.x, box.y + box.h - w, box.w, w, green);
		r_.rect(box.x, box.y + w, w, box.h - w * 2, green), r_.rect(box.x + box.w - w, box.y + w, w, box.h - w * 2, green);
	}
	if (price) {
		const std::string s = std::to_string(price);
		const float w = t_.width(Font::Bold, text, s) + text * 1.4f, x = r.x + (r.w - w) / 2, y = box.y + box.h + 3 * S;
		resIcon(kGold, x, y, text * 1.25f);
		const Player &p = world.players[size_t(me)];
		t_.draw(Font::Bold, text, x + text * 1.4f, y, s, p.res[kGold] >= price || p.cheats.freeCost ? kPale : kBad);
	} else if (!label.empty()) t_.draw(Font::Body, text, r.x + r.w / 2, box.y + box.h + 2 * S, t_.fit(Font::Body, text, label, r.w), kDim, Align::Center);
}

void Game::itemCard(Rect r, int id)
{
	const ItemDef *d = rules_.loot.item(id);
	if (!d) return;
	float y = r.y;
	const float w = t_.draw(Font::Title, 28 * S, r.x, y, d->name, qualityColor(d->quality));
	std::string side = qualityName(d->quality);
	side = std::string("   ") + placeName(Loot::placeOf(*d)) + ", " + side;
	t_.draw(Font::Body, 21 * S, r.x + w, y + 7 * S, t_.fit(Font::Body, 21 * S, side, r.w - w), kDim);
	y += 40 * S;
	auto lines = [&](const std::string &s, Color c, float size) {
		if (s.empty()) return;
		for (const std::string &l : t_.wrap(Font::Body, size, s, r.w)) {
			if (y + size > r.y + r.h) return;
			t_.draw(Font::Body, size, r.x, y, l, c), y += size * 1.28f;
		}
	};
	lines(powerList(d->powers), kGood, 23 * S);
	lines(d->desc, kDim, 21 * S);
	for (const ItemSet &s : rules_.loot.sets) {
		if (std::find(s.items.begin(), s.items.end(), i16(id)) == s.items.end()) continue;
		const auto &worn = world.players[size_t(me)].heroSetup.pack.worn;
		const long have = std::count_if(s.items.begin(), s.items.end(), [&](i16 i) { return std::find(worn.begin(), worn.end(), i) != worn.end(); });
		lines(fmt(tr("Conjunto %s (%d de %d vestidos): %s", "%s set (%d of %d worn): %s", "Conjunto %s (%d de %d puestos): %s"), s.name.c_str(), int(have), int(s.items.size()), powerList(s.powers).c_str()), have == long(s.items.size()) ? rgb(0x58DCA8) : kDim, 21 * S);
	}
}

void Game::packOrder(int act, int x, int y)
{
	Cmd c;
	c.type = CmdType::Pack, c.arg = act, c.x = x, c.y = y;
	if (const Chest *b = act == paMove ? box() : nullptr) c.order.x = b->cx, c.order.y = b->cy;
	issue(c);
}

// ---------------------------------------------------------------- baús

const Chest *Game::box() const
{
	const Chest *other = nullptr;
	for (const Chest &c : world.chests) {
		if (!world.reaches(me, c)) continue;
		if (c.cy * world.w + c.cx == box_) return &c;
		if (!other || (other->empty() && !c.empty())) other = &c;
	}
	return other;
}

void Game::openBox(const Chest &c)
{
	panel_ = kBagPanel, slot_ = -1, box_ = c.cy * world.w + c.cx;
	if (std::find(met_.begin(), met_.end(), box_) == met_.end()) met_.push_back(box_);
	setMode(kNormal);
	a_.play("Garrison.wav", 0.5f);
}

/// Como no original: o inventário se abre quando o herói encosta num baú que tem alguma coisa.
void Game::watchChests()
{
	const auto cell = [&](const Chest &c) { return c.cy * world.w + c.cx; };
	const auto near = [&](int at) { return std::any_of(world.chests.begin(), world.chests.end(), [&](const Chest &c) { return cell(c) == at && world.reaches(me, c); }); };
	std::erase_if(met_, [&](int at) { return !near(at); });
	if (demo || ending_ || resultShown_) return;
	if (panel_ == kBagPanel) {
		if (const Chest *c = box(); c && std::find(met_.begin(), met_.end(), cell(*c)) == met_.end()) met_.push_back(cell(*c));
		return;
	}
	if (panel_ != kNoPanel || mode_ != kNormal) return;
	for (const Chest &c : world.chests)
		if (!c.empty() && world.reaches(me, c) && std::find(met_.begin(), met_.end(), cell(c)) == met_.end()) return openBox(c);
}

/// Um clique em [to] leva para lá o item de [from]? É o que fica verde.
bool Game::goesTo(int from, int to) const
{
	if (panel_ != kBagPanel || from < 0 || from / 100 == to / 100) return false;
	const int item = itemAt(from), other = itemAt(to);
	if (!item || !world.fitsSlot(item, to) || (other && !world.fitsSlot(other, from))) return false;
	// O lugar ocupado de uma mochila ou de um baú só serve de troca quando não há outro livre ali.
	if (!other || to < kSlotBag) return true;
	const int base = to / 100 * 100, room = base == kSlotBag ? kBag : int(Chest().items.size());
	for (int i = 0; i < room; i++)
		if (!itemAt(base + i)) return false;
	return true;
}

void Game::moveItem(int from, int to)
{
	packOrder(paMove, from, to);
	slot_ = -1, lastClick_ = -10;
	a_.play("Garrison.wav", 0.4f);
}

/// Onde o item do baú vai parar sem que se escolha: no corpo ou na mochila; -1 = não há lugar.
int Game::placeFor(int item, bool worn) const
{
	const ItemDef *d = rules_.loot.item(item);
	if (!d) return -1;
	const int at = worn ? kSlotWorn + Loot::placeOf(*d) : kSlotBag, room = worn ? Loot::roomOf(Loot::placeOf(*d)) : kBag;
	for (int i = 0; i < room; i++)
		if (!itemAt(at + i)) return at + i;
	return -1;
}

void Game::drink(int potion)
{
	const Player &p = world.players[size_t(me)];
	const Ent *h = world.get(p.hero);
	if (!h) return selectHero(false);
	const char *why = !p.heroSetup.pack.potions[size_t(potion)] ? tr("Acabaram essas poções", "You are out of those potions", "Se acabaron esas pociones")
		: potion == kHealing && h->hp >= h->maxHp ? tr("O herói está com a vida cheia", "The hero is at full life", "El héroe tiene la vida completa")
		: potion == kEnergy && h->mana >= h->maxMana ? tr("O herói está com a mana cheia", "The hero is at full mana", "El héroe tiene el maná completo") : nullptr;
	if (why) return say(why, rgb(0xFFC060));
	packOrder(paDrink, potion);
}

void Game::pressBag(const Button &b)
{
	const int item = itemAt(slot_);
	switch (b.id) {
	case bBag:
		panel_ = panel_ == kBagPanel ? kNoPanel : kBagPanel, slot_ = box_ = -1;
		break;
	case bShopOpen: panel_ = kShop, slot_ = -1; break;
	case bQuestOpen: openQuest(); break;
	case bDrink: drink(b.arg); break;
	case bSlot: {
		if (goesTo(slot_, b.arg)) return moveItem(slot_, b.arg);
		const bool twice = slot_ == b.arg && real_ - lastClick_ < 0.4;
		slot_ = b.arg, lastClick_ = real_;
		if (!twice) break;
		lastClick_ = -10;
		if (slot_ >= kSlotChest) { // do baú: veste se o lugar está vago, senão guarda
			int to = placeFor(item, true);
			if (to < 0) to = placeFor(item, false);
			if (item && to >= 0) moveItem(slot_, to);
			else if (item) a_.play("Error.wav", 0.5f);
		} else if (slot_ >= kSlotPotion) panel_ == kShop ? packOrder(paBuyPotion, slot_ - kSlotPotion) : drink(slot_ - kSlotPotion);
		else if (slot_ >= kSlotGood) packOrder(paBuy, slot_ - kSlotGood);
		else if (slot_ >= kSlotBag) packOrder(panel_ == kShop ? paSell : paWear, slot_ - kSlotBag);
		else packOrder(paTakeOff, slot_);
		break;
	}
	case bWear:
		if (!item) break;
		if (slot_ >= kSlotChest) {
			const int to = placeFor(item, true);
			return moveItem(slot_, to >= 0 ? to : kSlotWorn + Loot::placeOf(*rules_.loot.item(item))); // o que estava vestido fica no baú
		}
		if (slot_ < kSlotBag) packOrder(paTakeOff, slot_);
		else packOrder(paWear, slot_ - kSlotBag);
		a_.play("Garrison.wav", 0.4f);
		break;
	case bTake:
		if (const int to = placeFor(item, false); to >= 0) moveItem(slot_, to);
		break;
	case bDrop:
		if (slot_ >= kSlotBag && slot_ < kSlotGood) packOrder(paDrop, slot_ - kSlotBag);
		break;
	case bSell:
		if (slot_ >= kSlotBag && slot_ < kSlotGood) packOrder(paSell, slot_ - kSlotBag);
		a_.play("merchant.wav", 0.5f);
		break;
	case bBuy:
		if (slot_ >= kSlotPotion) packOrder(paBuyPotion, slot_ - kSlotPotion);
		else if (slot_ >= kSlotGood) packOrder(paBuy, slot_ - kSlotGood);
		break;
	case bQuestYes:
	case bQuestNo: {
		panel_ = kNoPanel;
		Cmd c;
		c.type = CmdType::Quest, c.ids = { talk_.house }, c.arg = b.id == bQuestYes;
		issue(c);
		break;
	}
	default: break;
	}
}

// ---------------------------------------------------------------- inventário e loja

void Game::panelBag(Rect r)
{
	const Player &p = world.players[size_t(me)];
	const Pack &k = p.heroSetup.pack;
	const Ent *h = world.get(p.hero);
	const float g = 9 * S, cw = 113 * S, ch = 150 * S, side = 4 * cw + 3 * g, top = r.y + 38 * S;
	t_.draw(Font::Bold, 24 * S, r.x, r.y - 2 * S, tr("Vestido", "Worn", "Puesto"), kAmber);
	for (int i = 0; i < kWorn; i++) {
		static constexpr int order[] = { 0, 3, 1, 6, 2, 8, 7, 4, 5, 9, 10 }; // como se lê um corpo: mãos, peito, cabeça...
		const int at = order[i];
		itemSlot({ r.x + float(i % 4) * (cw + g), top + float(i / 4) * (ch + g), cw, ch }, kSlotWorn + at, k.worn[size_t(at)], placeName(at), 0, "");
	}
	const float bx = r.x + r.w - side;
	int full = 0;
	for (i16 id : k.bag) full += id != 0;
	t_.draw(Font::Bold, 24 * S, bx, r.y - 2 * S, fmt(tr("Mochila  %d/%d", "Bag  %d/%d", "Mochila  %d/%d"), full, kBag), kAmber);
	for (int i = 0; i < kBag; i++) {
		const ItemDef *d = rules_.loot.item(k.bag[size_t(i)]);
		itemSlot({ bx + float(i % 4) * (cw + g), top + float(i / 4) * (ch + g), cw, ch }, kSlotBag + i, k.bag[size_t(i)], d ? placeName(Loot::placeOf(*d)) : " ");
	}
	// No meio: o baú em que o herói encostou ou, longe deles, o herói e as poções.
	const Chest *chest = box();
	const float mx = r.x + side, mw = r.w - side * 2, face = std::min(mw - 30 * S, 150 * S), fx = mx + (mw - face) / 2;
	if (chest) {
		const float pw = std::min((mw - 30 * S - g) / 2, cw), px = mx + (mw - pw * 2 - g) / 2, pic = 150 * S;
		t_.draw(Font::Bold, 24 * S, mx + mw / 2, r.y - 2 * S, tr("Baú", "Chest", "Cofre"), kAmber, Align::Center);
		r_.glow(mx + mw / 2, top + pic * 0.55f, pw, pic * 0.5f, rgb(0xFFC850, chest->empty() ? 30 : 90));
		art_->chestIn(mx + 12 * S, top, mw - 24 * S, pic, chest->empty());
		for (int i = 0; i < int(chest->items.size()); i++) {
			const int id = chest->items[size_t(i)];
			const ItemDef *d = rules_.loot.item(id);
			itemSlot({ px + float(i % 2) * (pw + g), top + ch + g + float(i / 2) * (ch + g), pw, ch }, kSlotChest + i, id, d ? placeName(Loot::placeOf(*d)) : " ");
		}
	} else {
		r_.rect(fx - 2 * S, top - 2 * S, face + 4 * S, face + 4 * S, kEdge);
		r_.gradient(fx, top, face, face, rgb(0x3A3228), rgb(0x14100C));
		r_.clip(fx, top, face, face);
		drawHeroFace({ fx, top, face, face }, h ? Color {} : rgb(0x707070));
		r_.noClip();
		const float ph = 134 * S, pw = std::min(mw - 24 * S, 128 * S), px = mx + (mw - pw) / 2;
		for (int i = 0; i < kPotions; i++) {
			const Rect q { px, top + face + 22 * S + float(i) * (ph + 16 * S), pw, ph };
			iconButton(q, bDrink, i, true);
			buttons_.back().tipTitle = potionName(i), buttons_.back().tipText = potionText(i);
			drawPotion(i, { q.x, q.y, q.w, q.h - 12 * S }, k.potions[size_t(i)] > 0);
			t_.draw(Font::Bold, 26 * S, q.x + q.w - 9 * S, q.y + q.h - 36 * S, fmt("x%d", int(k.potions[size_t(i)])), kPale, Align::Right);
		}
	}
	// Embaixo: o item escolhido, ou a soma do que está vestido.
	const float by = top + 3 * (ch + g) + 6 * S, bw = 230 * S, bh = 56 * S;
	r_.rect(r.x, by, r.w, S, rgb(0x7D6538, 140));
	const int item = itemAt(slot_);
	const Rect card { r.x, by + 12 * S, r.w - bw - 30 * S, r.y + r.h - by - 12 * S };
	if (!item && chest && !chest->empty()) {
		t_.draw(Font::Bold, 23 * S, card.x, card.y, tr("O herói encontrou um baú", "The hero found a chest", "El héroe encontró un cofre"), kAmber);
		float y = card.y + 34 * S;
		for (const std::string &l : t_.wrap(Font::Body, 22 * S, tr("Escolha um item do baú e depois um dos espaços que ficam verdes: no corpo, ele é vestido; na mochila, fica guardado. Também dá para deixar no baú o que não quer mais.", "Pick an item in the chest, then one of the squares that turn green: on the body it is worn, in the bag it is kept. You can also leave in the chest what you no longer want.", "Elige un objeto del cofre y luego uno de los espacios que se ponen verdes: en el cuerpo, se lo pone; en la mochila, queda guardado. También puedes dejar en el cofre lo que ya no quieras."), r.w))
			t_.draw(Font::Body, 22 * S, card.x, y, l, kDim), y += 28 * S;
		return;
	}
	if (!item) {
		t_.draw(Font::Bold, 23 * S, card.x, card.y, tr("O que os itens e as bênçãos somam ao herói", "What items and blessings add to the hero", "Lo que los objetos y las bendiciones suman al héroe"), kAmber);
		float y = card.y + 34 * S;
		const std::string sum = bonusList(p.gear);
		for (const std::string &l : t_.wrap(Font::Body, 22 * S, sum.empty() ? tr("Nada ainda. Baús, lojas, missões e chefes dos covis dão itens.", "Nothing yet. Chests, shops, quests and lair bosses give items.", "Nada todavía. Los cofres, las tiendas, las misiones y los jefes de las guaridas dan objetos.") : sum, r.w))
			if (y < r.y + r.h - 10 * S) t_.draw(Font::Body, 22 * S, card.x, y, l, sum.empty() ? kDim : kGood), y += 28 * S;
		return;
	}
	itemCard(card, item);
	const float x = r.x + r.w - bw;
	button({ x, by + 16 * S, bw, bh }, bWear, slot_ < kSlotBag ? tr("Tirar", "Take off", "Quitar") : tr("Vestir", "Wear", "Ponerse"), true);
	if (slot_ >= kSlotChest) button({ x, by + 26 * S + bh, bw, bh }, bTake, tr("Guardar na mochila", "Put in the bag", "Guardar en la mochila"), false, placeFor(item, false) >= 0);
	else if (slot_ >= kSlotBag) button({ x, by + 26 * S + bh, bw, bh }, bDrop, chest ? tr("Deixar no baú", "Leave in the chest", "Dejar en el cofre") : tr("Largar no chão", "Drop", "Soltar"), false, h && !h->hidden);
}

void Game::panelShop(Rect r)
{
	const Player &p = world.players[size_t(me)];
	const Ent *shop = world.shopOf(me);
	if (!shop) {
		t_.draw(Font::Body, 26 * S, r.x + r.w / 2, r.y + r.h * 0.4f, tr("O herói precisa estar ao lado da loja.", "The hero must be next to the shop.", "El héroe debe estar junto a la tienda."), kDim, Align::Center);
		return;
	}
	const Pack &k = p.heroSetup.pack;
	const float g = 9 * S, cw = 113 * S, ch = 156 * S, side = 4 * cw + 3 * g, top = r.y + 38 * S;
	t_.draw(Font::Bold, 24 * S, r.x, r.y - 2 * S, tr("À venda", "For sale", "En venta"), kAmber);
	for (int i = 0; i < kMaxGoods + kPotions; i++) {
		const Rect q { r.x + float(i % 4) * (cw + g), top + float(i / 4) * (ch + g), cw, ch };
		if (i >= kMaxGoods) itemSlot(q, kSlotPotion + i - kMaxGoods, 0, "", world.potionPrice(me));
		else {
			const int id = size_t(i) < shop->goods.size() ? shop->goods[size_t(i)] : 0;
			itemSlot(q, kSlotGood + i, id, id ? "" : " ", id ? world.priceOf(me, id) : 0, tr("vendido", "sold", "vendido"));
		}
	}
	float y = top + 2 * (ch + g) + 10 * S;
	resIcon(kGold, r.x, y, 44 * S);
	t_.draw(Font::Bold, 34 * S, r.x + 54 * S, y, std::to_string(p.res[kGold]), kPale);
	y += 56 * S;
	const std::string note = p.markup > 0 ? fmt(tr("Preços %d%% mais altos: os lojistas souberam do que você atacou.", "Prices are %d%% higher: the merchants heard what you attacked.", "Precios un %d%% más altos: los tenderos supieron lo que atacaste."), p.markup)
		: std::string(tr("Escolha algo para ver o que faz. Dois cliques compram ou vendem na hora.", "Pick something to see what it does. Double-click buys or sells right away.", "Elige algo para ver qué hace. Dos clics compran o venden al instante."));
	for (const std::string &l : t_.wrap(Font::Body, 21 * S, note, side)) t_.draw(Font::Body, 21 * S, r.x, y, l, p.markup > 0 ? kBad : kDim), y += 27 * S;
	const float bx = r.x + r.w - side;
	t_.draw(Font::Bold, 24 * S, bx, r.y - 2 * S, tr("Sua mochila (preço de venda)", "Your bag (resale price)", "Tu mochila (precio de venta)"), kAmber);
	for (int i = 0; i < kBag; i++) {
		const int id = k.bag[size_t(i)];
		itemSlot({ bx + float(i % 4) * (cw + g), top + float(i / 4) * (ch + g), cw, ch }, kSlotBag + i, id, id ? "" : " ", id ? world.resaleOf(id) : 0);
	}
	const float by = top + 3 * (ch + g) + 6 * S, bw = 260 * S, bh = 56 * S, x = r.x + r.w - bw;
	r_.rect(r.x, by, r.w, S, rgb(0x7D6538, 140));
	const Rect card { r.x, by + 12 * S, r.w - bw - 30 * S, r.y + r.h - by - 12 * S };
	const int item = itemAt(slot_);
	if (slot_ >= kSlotPotion) {
		t_.draw(Font::Title, 28 * S, card.x, card.y, fmt("%s   x%d", potionName(slot_ - kSlotPotion), int(k.potions[size_t(slot_ - kSlotPotion)])), kAmber);
		float ty = card.y + 40 * S;
		for (const std::string &s : split(potionText(slot_ - kSlotPotion), "\n")) t_.draw(Font::Body, 22 * S, card.x, ty, s, kPale), ty += 28 * S;
	} else if (item) itemCard(card, item);
	else return;
	if (slot_ >= kSlotGood) {
		const int price = slot_ >= kSlotPotion ? world.potionPrice(me) : world.priceOf(me, item);
		button({ x, by + 16 * S, bw, bh }, bBuy, fmt(tr("Comprar por %d", "Buy for %d", "Comprar por %d"), price), true, p.res[kGold] >= price || p.cheats.freeCost);
	} else if (slot_ >= kSlotBag) {
		button({ x, by + 16 * S, bw, bh }, bSell, fmt(tr("Vender por %d", "Sell for %d", "Vender por %d"), world.resaleOf(item)), true);
		button({ x, by + 26 * S + bh, bw, bh }, bWear, tr("Vestir", "Wear", "Ponerse"));
	}
}

// ---------------------------------------------------------------- missões

std::string Game::questWords(const std::string &text, const QuestDef &, const std::string &leader) const
{
	std::string s = text;
	for (size_t p; (p = s.find("~NAME~")) != std::string::npos;) s.replace(p, 6, leader.empty() ? tr("um viajante", "a traveller", "un viajero") : leader);
	return s;
}

std::string Game::questSummary(const QuestDef &q) const
{
	const std::string what = q.code ? rules_.nameOf(q.code) : "";
	switch (q.kind) {
	case QuestKind::Bring: return fmt(tr("Leve %d de %s", "Bring %d %s", "Lleva %d de %s"), q.amount, resourceName(int(std::string_view("GMCS").find(q.code[0])) & 3));
	case QuestKind::Kill: return fmt(tr("Mate %d inimigos", "Slay %d enemies", "Mata a %d enemigos"), q.amount);
	case QuestKind::Raze: return fmt(tr("Destrua %d construções inimigas", "Destroy %d enemy buildings", "Destruye %d construcciones enemigas"), q.amount);
	case QuestKind::Convert: return fmt(tr("Converta %d construções inimigas", "Convert %d enemy buildings", "Convierte %d construcciones enemigas"), q.amount);
	case QuestKind::KillHero: return tr("Mate um herói inimigo", "Slay an enemy hero", "Mata a un héroe enemigo");
	case QuestKind::KillUnit: return fmt(tr("Mate %d: %s", "Slay %d: %s", "Mata %d: %s"), q.amount, what.c_str());
	case QuestKind::RazeBuilding: return fmt(tr("Destrua %d: %s", "Destroy %d: %s", "Destruye %d: %s"), q.amount, what.c_str());
	default: return fmt(tr("Tome ou construa %d: %s", "Take or build %d: %s", "Toma o construye %d: %s"), q.amount, what.c_str());
	}
}

std::string Game::payText(const QuestDef &q) const
{
	std::string s;
	auto add = [&](const std::string &t) { s += (s.empty() ? "" : ", ") + t; };
	for (int i = 0; i < kResCount; i++)
		if (q.pay[size_t(i)]) add(fmt(tr("%d de %s", "%d %s", "%d de %s"), q.pay[size_t(i)], resourceName(i)));
	const bool same = q.leader && q.leader == q.troop && q.troops; // o chefe é um deles
	if (q.leader && !same) add(rules_.nameOf(q.leader));
	if (const int n = q.troops + same; q.troop && q.troops) add(n > 1 ? fmt("%d x %s", n, rules_.nameOf(q.troop).c_str()) : rules_.nameOf(q.troop));
	if (q.tech == Code("PSPR")) add(tr("um ponto numa habilidade", "a skill point", "un punto en una habilidad"));
	else if (q.tech) add(rules_.nameOf(q.tech));
	if (const ItemDef *d = rules_.loot.item(q.item)) add(d->name);
	return s.empty() ? tr("experiência", "experience", "experiencia") : s;
}

void Game::openQuest()
{
	const Player &p = world.players[size_t(me)];
	if (!world.questOf(me)) return say(tr("Sem missão no momento: leve o herói a um santuário ou mausoléu", "No quest right now: take the hero to a shrine or mausoleum", "Sin misión por ahora: lleva al héroe a un santuario o mausoleo"), rgb(0xFFC060));
	const bool brings = world.questMet(me, *world.questOf(me));
	talk_ = { p.quest.index, brings ? qnReady : qnWaiting, p.quest.house, p.quest.leader };
	panel_ = kQuest;
}

void Game::questNews(const Event &e)
{
	const int what = e.arg & 255, more = e.arg >> 8;
	const auto quest = [&](int i) -> const QuestDef * { return i >= 0 && size_t(i) < rules_.loot.quests.size() ? &rules_.loot.quests[size_t(i)] : nullptr; };
	const Ent *house = world.get(e.ent);
	switch (what) {
	case qnOffer:
		if (!house) return;
		talk_ = { house->carry - 1, qnOffer, e.ent, world.hostOf(*house) };
		panel_ = kQuest, setMode(kNormal);
		a_.play("message.wav", 0.7f);
		return;
	case qnClosed: {
		const int left = house ? house->rest - world.now : 0;
		say(!world.options().quests ? tr("Aqui ninguém dá missões nesta partida", "Nobody gives quests here in this match", "Aquí nadie da misiones en esta partida")
			: left > 0 ? fmt(tr("Ninguém aqui por enquanto: volte em %s", "Nobody here for now: come back in %s", "Nadie aquí por ahora: vuelve en %s"), clockOf(left).c_str()) : std::string(tr("Ninguém aqui por enquanto", "Nobody here for now", "Nadie aquí por ahora")), rgb(0xFFC060), e.x, e.y);
		return;
	}
	case qnBusy: say(tr("Termine primeiro a missão que você já aceitou", "Finish the quest you already accepted first", "Termina primero la misión que ya aceptaste"), rgb(0xFFC060), e.x, e.y); return;
	case qnWaiting: openQuest(), a_.play("message.wav", 0.7f); return;
	case qnTaken:
		if (const QuestDef *q = quest(more - 1)) say(fmt(tr("Missão: %s, em %s", "Quest: %s, within %s", "Misión: %s, en %s"), questSummary(*q).c_str(), clockOf(secs(q->limit)).c_str()), rgb(0xFFE080), e.x, e.y);
		a_.play("goodselect.wav", 0.6f);
		return;
	case qnReady: say(tr("Missão cumprida: volte ao santuário para receber a recompensa", "Quest fulfilled: return to the shrine for your reward", "Misión cumplida: vuelve al santuario por tu recompensa"), rgb(0xB8F090), e.x, e.y), a_.play("GainedLevel.wav", 0.7f); return;
	case qnDone:
		if (!quest(more - 1)) return;
		talk_ = { more - 1, qnDone, e.ent, talk_.leader };
		panel_ = kQuest, setMode(kNormal);
		a_.play("Statpop.wav", 0.8f);
		return;
	case qnLost: say(tr("O prazo da missão acabou", "The quest has expired", "Se acabó el plazo de la misión"), kBad, e.x, e.y), a_.play("Error.wav", 0.6f); return;
	case qnLearned: say(fmt(tr("O herói melhorou em: %s", "The hero improved in: %s", "El héroe mejoró en: %s"), skillName(more).c_str()), rgb(0x9AD0FF), e.x, e.y), a_.play("Magic.wav", 0.7f); return;
	default: return;
	}
}

void Game::panelQuest(Rect r)
{
	const auto &all = rules_.loot.quests;
	if (talk_.quest < 0 || size_t(talk_.quest) >= all.size()) return;
	const QuestDef &q = all[size_t(talk_.quest)];
	const Player &p = world.players[size_t(me)];
	const bool offer = talk_.news == qnOffer, running = p.quest.index == talk_.quest && !offer && talk_.news != qnDone;
	const float ph = std::min(r.h - 90 * S, 330 * S), pw = ph * 0.8f;
	r_.rect(r.x - 2 * S, r.y - 2 * S, pw + 4 * S, ph + 4 * S, kEdge);
	if (const Art::Pic face = art_->picture(q.portrait.str() + ".bmp", true, false); face.tex) r_.image(face.tex, r.x, r.y, pw, ph);
	else r_.gradient(r.x, r.y, pw, ph, rgb(0x3A3228), rgb(0x14100C));
	const float x = r.x + pw + 30 * S, w = r.x + r.w - x;
	float y = r.y - 4 * S;
	t_.draw(Font::Title, 32 * S, x, y, t_.fit(Font::Title, 32 * S, q.name, w), kPale);
	y += 50 * S;
	const bool now = offer && q.kind == QuestKind::Bring && world.questMet(me, q);
	const std::string text = questWords(talk_.news == qnDone ? q.done : now ? q.now : offer ? q.offer : q.summary, q, talk_.leader);
	for (const std::string &l : t_.wrap(Font::Body, 25 * S, text, w)) t_.draw(Font::Body, 25 * S, x, y, l, kPale), y += 32 * S;
	y += 12 * S;
	auto line = [&](const char *label, const std::string &s, Color c) {
		const float lw = t_.draw(Font::Bold, 22 * S, x, y, label, kAmber) + 8 * S;
		for (const std::string &l : t_.wrap(Font::Body, 22 * S, s, w - lw)) t_.draw(Font::Body, 22 * S, x + lw, y, l, c), y += 29 * S;
		y += 4 * S;
	};
	if (talk_.news != qnDone) {
		line(tr("Tarefa:", "Task:", "Tarea:"), questSummary(q), kPale);
		if (running && q.kind != QuestKind::Bring) line(tr("Feito:", "Done:", "Hecho:"), fmt("%d / %d", std::min(p.quest.count, q.amount), q.amount), world.questMet(me, q) ? kGood : kPale);
		line(tr("Prazo:", "Time:", "Plazo:"), clockOf(running ? std::max(0, p.quest.ends - world.now) : secs(q.limit)), kPale);
	}
	line(tr("Recompensa:", "Reward:", "Recompensa:"), payText(q), kGood);
	const float bh = 58 * S, by = r.y + r.h - bh, bw = 250 * S;
	if (offer) {
		button({ r.x + r.w - bw * 2 - 16 * S, by, bw, bh }, bQuestNo, tr("Recusar", "Refuse", "Rechazar"));
		button({ r.x + r.w - bw, by, bw, bh }, bQuestYes, now ? tr("Entregar", "Hand over", "Entregar") : tr("Aceitar", "Accept", "Aceptar"), true);
	} else button({ r.x + r.w - bw, by, bw, bh }, bClose, tr("Continuar", "Continue", "Continuar"), true);
}

// ---------------------------------------------------------------- no campo

const Chest *Game::chestNear(float wx, float wy) const
{
	const Chest *best = nullptr;
	float far = s_.touch ? 40.f : 28.f;
	for (const Chest &c : world.chests) {
		if (c.empty() || (!demo && !world.knows(me, c.cx, c.cy))) continue;
		const float d = std::hypot(wx - float(c.cx * kCellW + 16), wy - float(c.cy * kCellH + 8));
		if (d < far) far = d, best = &c;
	}
	return best;
}

void Game::drawChest(const Chest &c)
{
	const float x = float(c.cx * kCellW + kCellW / 2), y = float(c.cy * kCellH + kCellH / 2), beat = float(std::sin(clock_ * 2.6 + c.cx) * 0.5 + 0.5);
	if (c.empty()) return art_->chest(x, y, true);
	r_.glow(x, y - 4, 34 + 6 * beat, 24 + 4 * beat, rgb(0xFFD860, u8(50 + 45 * beat)));
	art_->chest(x, y, false);
	// Uma centelha que corre pela tampa de tempos em tempos.
	const float t = float(std::fmod(clock_ * 0.5 + c.cy * 0.37, 1.0));
	if (t < 0.3f) {
		const float k = t / 0.3f, sx = x - 12 + 24 * k, sy = y - 12, l = 6 * std::sin(k * 3.1416f);
		r_.line(sx - l, sy, sx + l, sy, 1.4f, rgb(0xFFFFFF, 220)), r_.line(sx, sy - l, sx, sy + l, 1.4f, rgb(0xFFFFFF, 220));
	}
}

void Game::drawBelt()
{
	const Player &p = world.players[size_t(me)];
	const Ent *h = world.get(p.hero);
	if (demo || !h) return;
	const bool T = s_.touch;
	const Pack &k = p.heroSetup.pack;
	const QuestDef *d = world.questOf(me);
	Rect box = belt_;
	if (T && d) box.w = std::max(box.w, 410 * S);
	frameBox(box);
	solid_.push_back(box);
	// As poções são mais largas: cabem o frasco, quantas restam e a barra do que elas devolvem.
	const float pad = 8 * S, g = 6 * S, unit = (box.w - pad * 2 - g * (d ? 3 : 2)) / (d ? 4.7f : 3.7f), ch = box.h - pad * 2;
	float x = box.x + pad;
	auto one = [&](float w, int id, int arg, const std::string &title, const std::string &text) {
		const Rect q { x, box.y + pad, w, ch };
		iconButton(q, id, arg, true);
		buttons_.back().tipTitle = title, buttons_.back().tipText = text;
		x += w + g;
		return q;
	};
	auto key = [&](Rect q, const char *c) {
		if (!T) t_.draw(Font::Bold, 15 * S, q.x + 5 * S, q.y + 2 * S, c, rgb(0xFFFFFF, 150));
	};
	auto pulse = [&](Rect q, int r, int gr, int b) { // chama a atenção
		const float e = 2.5f * S;
		const u8 a = u8(120 + 110 * std::sin(real_ * 6));
		const Color c { u8(r), u8(gr), u8(b), a };
		r_.rect(q.x, q.y, q.w, q.h, c.fade(0.22f));
		r_.rect(q.x, q.y, q.w, e, c), r_.rect(q.x, q.y + q.h - e, q.w, e, c);
		r_.rect(q.x, q.y + e, e, q.h - e * 2, c), r_.rect(q.x + q.w - e, q.y + e, e, q.h - e * 2, c);
	};
	for (int i = 0; i < kPotions; i++) {
		const int n = k.potions[size_t(i)], now = i == kHealing ? h->hp : h->mana, most = std::max(1, i == kHealing ? h->maxHp : h->maxMana);
		const bool low = i == kHealing && now * 100 < most * 35;
		const Rect q = one(unit * 1.35f, bDrink, i, potionName(i), fmt(i == kHealing ? tr("Vida do herói: %d de %d\n", "Hero's life: %d of %d\n", "Vida del héroe: %d de %d\n") : tr("Mana do herói: %d de %d\n", "Hero's mana: %d of %d\n", "Maná del héroe: %d de %d\n"), now, most) + potionText(i));
		if (low && n) pulse(q, 0xFF, 0x50, 0x40); // pouca vida e poção na mão
		const float foot = 8 * S, side = (q.h - foot) * 1.03f, z = q.h * 0.42f;
		drawPotion(i, { q.x + std::max(side * 0.06f, std::min(q.w * 0.5f, side * 0.6f) - side * 0.5f), q.y - 1.5f * S, side, side }, n > 0);
		bar({ q.x + 4 * S, q.y + q.h - foot - 4 * S, q.w - 8 * S, foot }, float(now) / float(most), i == kEnergy ? rgb(0x4F8CFF) : low ? rgb(0xF04030) : rgb(0x3BD84A));
		const std::string s = std::to_string(n);
		const float tx = q.x + q.w - 7 * S, ty = q.y + q.h - foot - 5 * S - z * 1.16f, o = std::max(1.f, 1.5f * S);
		for (int c = 0; c < 4; c++) t_.draw(Font::Bold, z, tx + (c & 1 ? o : -o), ty + (c & 2 ? o : -o), s, rgb(0x080604, 210), Align::Right, false);
		t_.draw(Font::Bold, z, tx, ty, s, n ? rgb(0xFFF4D8) : rgb(0x8C8270), Align::Right);
		key(q, i == kHealing ? "H" : "M");
	}
	Rect q = one(unit, bBag, 0, tr("Inventário", "Inventory", "Inventario"), tr("Itens vestidos, mochila e poções do herói.\nTecla I", "Worn items, bag and potions of the hero.\nI key", "Objetos puestos, mochila y pociones del héroe.\nTecla I"));
	const float face = std::min(q.w, q.h) - 6 * S, e = 3 * S;
	r_.rect(q.x + e, q.y + e, q.w - e * 2, q.h - e * 2, rgb(0x000000)); // o fundo da folha de itens
	drawBagIcon({ q.x + (q.w - face) / 2, q.y + (q.h - face) / 2, face, face });
	key(q, "I");
	if (!d) return;
	const int left = std::max(0, p.quest.ends - world.now);
	const bool met = world.questMet(me, *d);
	q = one(unit, bQuestOpen, 0, d->name, questSummary(*d) + fmt(tr("\nPrazo: %s\nTecla J", "\nTime left: %s\nJ key", "\nPlazo: %s\nTecla J"), clockOf(left).c_str()));
	const float ic = std::min(q.w * 0.8f, q.h * 0.68f);
	drawActionIcon(21, { q.x + (q.w - ic) / 2, q.y + q.h * 0.04f, ic, ic }, true);
	if (met) pulse(q, 0x8C, 0xFF, 0x90);
	t_.draw(Font::Bold, q.h * 0.25f, q.x + q.w / 2, q.y + q.h * 0.7f, d->kind == QuestKind::Bring || met || int(real_ / 3) % 2 ? clockOf(left) : fmt("%d/%d", p.quest.count, d->amount), left < secs(60) ? kBad : met ? kGood : kPale, Align::Center);
	key(q, "J");
}

// ---------------------------------------------------------------- aliados

bool Game::hasAllies() const
{
	for (int i = 0; i < kMaxPlayers; i++)
		if (const Player &p = world.players[size_t(i)]; i != me && p.ctl != Ctl::Closed && !p.defeated && world.allied(me, i)) return true;
	return false;
}

void Game::panelAllies(Rect r)
{
	const Player &p = world.players[size_t(me)];
	bool friends = false;
	for (int i = 0; i < kMaxPlayers; i++) friends |= i != me && world.players[size_t(i)].ctl != Ctl::Closed && world.allied(me, i) && !world.players[size_t(i)].defeated;
	t_.draw(Font::Body, 23 * S, r.x + r.w / 2, r.y, friends ? tr("Mande 100 de um recurso para um aliado.", "Send 100 of a resource to an ally.", "Envía 100 de un recurso a un aliado.")
		: tr("Nenhum aliado nesta batalha.", "No allies in this battle.", "Ningún aliado en esta batalla."), kPale, Align::Center);
	float y = r.y + 50 * S;
	const float h = 60 * S, left = 330 * S, w = (r.w - left) / 4;
	for (int i = 0; i < kMaxPlayers; i++) {
		const Player &o = world.players[size_t(i)];
		if (i == me || o.ctl == Ctl::Closed) continue;
		const bool ally = world.allied(me, i);
		r_.rect(r.x, y + 18 * S, 22 * S, 22 * S, rgb(kTeamRgb[o.color]));
		t_.draw(Font::Bold, 24 * S, r.x + 34 * S, y + 4 * S, t_.fit(Font::Bold, 24 * S, o.name, left - 44 * S), o.defeated ? kDim : kPale);
		t_.draw(Font::Body, 19 * S, r.x + 34 * S, y + 32 * S, o.defeated ? tr("derrotado", "defeated", "derrotado") : ally ? tr("aliado", "ally", "aliado") : tr("inimigo", "enemy", "enemigo"), o.defeated ? kDim : ally ? kGood : kBad);
		for (int k = 0; ally && !o.defeated && k < kResCount; k++) {
			const Rect q { r.x + left + w * float(k) + 4 * S, y, w - 8 * S, h - 6 * S };
			button(q, bGive, "", false, p.res[size_t(k)] >= 100, i * 4 + k);
			resIcon(k, q.x + 14 * S, q.y + 9 * S, q.h - 18 * S);
			t_.draw(Font::Bold, 23 * S, q.x + q.w - 14 * S, q.y + q.h * 0.24f, "+100", p.res[size_t(k)] >= 100 ? kPale : kDim, Align::Right);
		}
		y += h + 10 * S;
	}
}
