// A interface da partida: recursos, minimapa, seleção, comandos, mensagens e explicações.
#include "game/game.h"
#include "game/ids.h"

#include <SDL.h>
#include <cmath>

namespace {
constexpr Color kAmber = rgb(0xD9B45B), kPale = rgb(0xF0E4C8), kDim = rgb(0xB0A286), kEdge = rgb(0x7D6538), kBad = rgb(0xFF7A5A), kGood = rgb(0xA8EE8A);
struct IconRow {
	char race;
	const char *codes;
};
const IconRow kResearchIcons[] = {
#include "data/research_icons.inc"
};
const char *resName(int r)
{
	switch (r) {
	case 0: return tr("Ouro", "Gold", "Oro");
	case 1: return tr("Metal", "Metal", "Metal");
	case 2: return tr("Cristal", "Crystal", "Cristal");
	default: return tr("Pedra", "Stone", "Piedra");
	}
}
const char *typeName(int t)
{
	switch (t) {
	case 0: return tr("perfuração", "piercing", "perforación");
	case 1: return tr("gelo", "cold", "hielo");
	case 2: return tr("elétrico", "electric", "eléctrico");
	case 3: return tr("fogo", "fire", "fuego");
	case 4: return tr("magia", "magic", "magia");
	case 5: return tr("esmagamento", "crushing", "aplastamiento");
	default: return tr("corte", "slashing", "corte");
	}
}
const char *spellName(int s)
{
	switch (s) {
	case kSpellHeal: return tr("Cura", "Healing", "Curación");
	case kSpellBolt: return tr("Raio", "Lightning", "Rayo");
	case kSpellSummon: return tr("Convocação", "Summoning", "Invocación");
	case kSpellFury: return tr("Fúria", "Battle fury", "Furia");
	case kSpellRecall: return tr("Retorno", "Recall", "Retorno");
	case kSpellFireRing: return tr("Anel de Fogo", "Ring of Fire", "Anillo de Fuego");
	case kSpellIceStorm: return tr("Tempestade de Gelo", "Ice Storm", "Tormenta de Hielo");
	case kSpellPoison: return tr("Nuvem de Veneno", "Poison Cloud", "Nube de Veneno");
	case kSpellStun: return tr("Rajada Psíquica", "Psychic Blast", "Ráfaga Psíquica");
	case kSpellAwe: return tr("Assombro", "Awe", "Asombro");
	case kSpellLearn: return tr("Chama da Alma", "Soul Flame", "Llama del Alma");
	case kSpellRepair: return tr("Poder da Terra", "Earthpower", "Poder de la Tierra");
	case kSpellAcquire: return tr("Tomar Minas", "Acquire", "Tomar Minas");
	case kSpellDaemon: return tr("Portão Demoníaco", "Daemongate", "Portal Demoníaco");
	case kSpellGolem: return tr("Chamado das Pedras", "Stonecall", "Llamada de las Piedras");
	case kSpellSpiders: return tr("Chamado de Kargoth", "Call of Kargoth", "Llamada de Kargoth");
	case kSpellArmageddon: return tr("Armagedom", "Armageddon", "Armagedón");
	default: return tr("Pavor", "Dread", "Pavor");
	}
}
const char *spellText(int s)
{
	switch (s) {
	case kSpellHeal: return tr("Cura as tropas em volta do herói e tira veneno e doença.", "Heals troops around the hero and removes poison and disease.", "Cura a las tropas cercanas al héroe y quita veneno y enfermedad.");
	case kSpellBolt: return tr("Um raio atinge os inimigos no ponto escolhido.", "Lightning strikes the enemies at the chosen spot.", "Un rayo golpea a los enemigos en el punto elegido.");
	case kSpellSummon: return tr("Chama criaturas para lutar ao seu lado.", "Calls creatures to fight by your side.", "Llama criaturas para luchar a tu lado.");
	case kSpellFury: return tr("As tropas em volta do herói atacam com mais força por um tempo.", "Troops around the hero hit harder for a while.", "Las tropas cercanas al héroe atacan con más fuerza por un tiempo.");
	case kSpellRecall: return tr("Leva o herói e as tropas próximas de volta ao castelo.", "Takes the hero and nearby troops back to the keep.", "Lleva al héroe y las tropas cercanas de vuelta al castillo.");
	case kSpellFireRing: return tr("Queima os inimigos colados ao herói e os deixa em chamas.", "Burns the enemies next to the hero and sets them ablaze.", "Quema a los enemigos pegados al héroe y los deja en llamas.");
	case kSpellIceStorm: return tr("Granizo fere e congela os inimigos no ponto escolhido.", "Hail hurts and freezes the enemies at the chosen spot.", "El granizo hiere y congela a los enemigos en el punto elegido.");
	case kSpellPoison: return tr("Envenena e adoece os inimigos em volta do herói.", "Poisons and sickens the enemies around the hero.", "Envenena y enferma a los enemigos cercanos al héroe.");
	case kSpellStun: return tr("Atordoa os inimigos em volta do herói por alguns segundos.", "Stuns the enemies around the hero for a few seconds.", "Aturde a los enemigos cercanos al héroe unos segundos.");
	case kSpellAwe: return tr("Os inimigos em volta do herói ficam lentos e param de atirar.", "Enemies around the hero slow down and stop shooting.", "Los enemigos cercanos al héroe se vuelven lentos y dejan de disparar.");
	case kSpellLearn: return tr("Dá experiência às tropas em volta do herói.", "Gives experience to the troops around the hero.", "Da experiencia a las tropas cercanas al héroe.");
	case kSpellRepair: return tr("Conserta as construções em volta do herói.", "Repairs the buildings around the hero.", "Repara las construcciones cercanas al héroe.");
	case kSpellAcquire: return tr("Toma na hora todas as minas em volta do herói.", "Instantly takes every mine around the hero.", "Toma al instante todas las minas cercanas al héroe.");
	case kSpellDaemon: return tr("Chama um demônio para lutar ao seu lado.", "Calls a daemon to fight by your side.", "Llama a un demonio para luchar a tu lado.");
	case kSpellGolem: return tr("Chama um elemental da terra.", "Calls an earth elemental.", "Llama a un elemental de tierra.");
	case kSpellSpiders: return tr("Chama oito aranhas e oito rainhas.", "Calls eight spiders and eight queens.", "Llama a ocho arañas y ocho reinas.");
	case kSpellArmageddon: return tr("Fogo do céu castiga tropas e construções inimigas numa área enorme.", "Fire from the sky batters enemy troops and buildings over a huge area.", "Fuego del cielo castiga tropas y construcciones enemigas en un área enorme.");
	default: return tr("Os inimigos no ponto escolhido fogem apavorados.", "Enemies at the chosen spot flee in terror.", "Los enemigos en el punto elegido huyen aterrados.");
	}
}
const int kSpellIcons[kSpellCount] = { 23, 7, 46, 2, 30, 53, 49, 86, 87, 22, 8, 20, 26, 28, 47, 6, 78, 93 };
std::string clockOf(int seconds) { return seconds >= 3600 ? fmt("%d:%02d:%02d", seconds / 3600, seconds / 60 % 60, seconds % 60) : fmt("%02d:%02d", seconds / 60, seconds % 60); }

struct Choice {
	int icon;
	const char *name, *text;
};
Choice formInfo(Form f)
{
	switch (f) {
	case Form::Block: return { 33, tr("Bloco", "Block", "Bloque"), tr("Fileiras fechadas.", "Close ranks.", "Filas cerradas.") };
	case Form::Circle: return { 34, tr("Círculo", "Circle", "Círculo"), tr("Em volta do ponto escolhido; quem atira e o herói ficam no meio.", "Around the chosen spot; shooters and the hero stay in the middle.", "Alrededor del punto elegido; los tiradores y el héroe quedan en el centro.") };
	case Form::Wedge: return { 35, tr("Cunha", "Wedge", "Cuña"), tr("Uma ponta virada para o inimigo.", "A point facing the enemy.", "Una punta hacia el enemigo.") };
	case Form::Skirmish: return { 36, tr("Espalhada", "Skirmish", "Dispersa"), tr("Todos longe uns dos outros: bom contra magias e catapultas.", "Everyone spread out: good against spells and catapults.", "Todos separados: bueno contra hechizos y catapultas.") };
	case Form::Line: return { 37, tr("Linha", "Line", "Línea"), tr("Duas fileiras largas, quem atira atrás.", "Two wide ranks, shooters behind.", "Dos filas anchas, los tiradores detrás.") };
	case Form::SingleFile: return { 38, tr("Fila", "Single file", "Fila"), tr("Um atrás do outro.", "One behind the other.", "Uno detrás de otro.") };
	case Form::WideLine: return { 39, tr("Linha única", "Wide line", "Línea única"), tr("Uma fileira só, a mais larga.", "A single rank, the widest one.", "Una sola fila, la más ancha.") };
	default: return { 40, tr("Coluna", "Column", "Columna"), tr("Dois a dois: passa em lugar estreito.", "Two by two: fits through narrow places.", "De dos en dos: pasa por lugares estrechos.") };
	}
}
Choice moodInfo(Mood m)
{
	switch (m) {
	case Mood::Standard: return { 95, tr("Normal", "Standard", "Normal"), tr("Ataca quem chega perto e persegue um pouco.", "Attacks whoever comes close and chases a little.", "Ataca a quien se acerca y persigue un poco.") };
	case Mood::Coward: return { 43, tr("Medrosa", "Coward", "Cobarde"), tr("Foge do inimigo em vez de lutar.", "Runs from the enemy instead of fighting.", "Huye del enemigo en vez de luchar.") };
	case Mood::Stand: return { 32, tr("Firme", "Stand ground", "Firme"), tr("Luta sem sair do lugar.", "Fights without leaving the spot.", "Lucha sin moverse.") };
	case Mood::Defensive: return { 6, tr("Defensiva", "Defensive", "Defensiva"), tr("Ataca quem chega perto e volta para o lugar.", "Attacks whoever comes close, then returns to its place.", "Ataca a quien se acerca y vuelve a su lugar.") };
	case Mood::Aggressive: return { 2, tr("Agressiva", "Aggressive", "Agresiva"), tr("Enxerga o inimigo de mais longe e persegue.", "Goes for enemies from farther away and chases them.", "Va por enemigos más lejanos y los persigue.") };
	case Mood::Rampant: return { 46, tr("Feroz", "Rampant", "Feroz"), tr("Procura o inimigo mais perto e não para de lutar.", "Looks for the nearest enemy and never stops fighting.", "Busca al enemigo más cercano y no deja de luchar.") };
	default: return { 29, tr("Batedora", "Scout", "Exploradora"), tr("Anda pelo mapa abrindo a névoa e evita lutar.", "Roams the map clearing the fog and avoids fights.", "Recorre el mapa despejando la niebla y evita luchar.") };
	}
}
} // namespace

const char *spellTitle(int spell) { return spellName(spell); }

// ---------------------------------------------------------------- peças

void Game::layout()
{
	const float W = float(r_.width()), H = float(r_.height());
	S = std::max(0.45f, std::min(H / 1080, W / 1700) * s_.uiScale);
	const bool T = s_.touch;
	const float side = float(s_.inset) + 10 * S;
	float maxW = (T ? 350 : 300) * S, maxH = (T ? 262 : 225) * S, aspect = world.w ? float(world.w * kCellW) / float(world.h * kCellH) : 1.33f;
	float mw = std::min(maxW, maxH * aspect), mh = mw / aspect;
	mini_ = { side + 6 * S, H - mh - 16 * S, mw, mh };
	const float belt = (T ? 80 : 54) * S; // acima do minimapa: poções, bolsa e missão do herói
	belt_ = { side, mini_.y - 6 * S - belt - 9 * S, belt * 4, belt };
	worldView_ = { 0, 0, W, H };
}

void Game::frameBox(Rect r, bool strong)
{
	const float e = std::max(1.f, std::round(1.5f * S));
	r_.rect(r.x - e * 2, r.y - e * 2, r.w + e * 4, r.h + e * 4, rgb(0x000000, 120));
	r_.gradient(r.x, r.y, r.w, r.h, strong ? rgb(0x2A2119, 250) : rgb(0x241C15, 226), strong ? rgb(0x120E0A, 252) : rgb(0x0F0C09, 236));
	r_.rect(r.x, r.y, r.w, e, kEdge), r_.rect(r.x, r.y + r.h - e, r.w, e, kEdge);
	r_.rect(r.x, r.y, e, r.h, kEdge), r_.rect(r.x + r.w - e, r.y, e, r.h, kEdge);
	r_.rect(r.x + e * 2, r.y + e * 2, r.w - e * 4, std::max(1.f, e * 0.6f), rgb(0xFFE8B0, 26));
	const float c = 7 * S;
	for (int i = 0; i < 4; i++) {
		float x = i & 1 ? r.x + r.w - c + e : r.x - e, y = i & 2 ? r.y + r.h - c + e : r.y - e;
		r_.rect(x, y, c, c, rgb(0x3A2C18)), r_.rect(x + e, y + e, c - e * 2, c - e * 2, kAmber);
	}
}

void Game::bar(Rect r, float k, Color c)
{
	k = std::clamp(k, 0.f, 1.f);
	r_.rect(r.x, r.y, r.w, r.h, rgb(0x050403, 220));
	float e = std::max(1.f, S);
	Color dark { u8(c.r * 0.55f), u8(c.g * 0.55f), u8(c.b * 0.55f), c.a };
	if (k > 0) r_.gradient(r.x + e, r.y + e, std::max(1.f, (r.w - e * 2) * k), r.h - e * 2, c, dark);
}

bool Game::button(Rect r, int id, const std::string &label, bool on, bool enabled, int arg)
{
	Button b;
	b.r = r, b.id = id, b.arg = arg, b.enabled = enabled;
	bool hot = enabled && r.has(mx_, my_) && (!s_.touch || pressed_);
	float e = std::max(1.f, std::round(1.2f * S));
	r_.rect(r.x, r.y, r.w, r.h, on ? kAmber : hot ? rgb(0xC09A4C) : rgb(0x5C4A2A));
	r_.gradient(r.x + e, r.y + e, r.w - e * 2, r.h - e * 2, on ? rgb(0x6B4E1E) : hot ? rgb(0x4A3820) : rgb(0x33281B), on ? rgb(0x3E2C10) : rgb(0x1B150E));
	if (!label.empty()) {
		float size = std::min(r.h * 0.5f, 27 * S * (s_.touch ? 1.25f : 1.f));
		float w = t_.width(Font::Bold, size, label);
		if (w > r.w - 12 * S) size *= (r.w - 12 * S) / w;
		t_.draw(Font::Bold, size, r.x + r.w / 2, r.y + (r.h - size * 1.2f) / 2, label, enabled ? (on ? rgb(0xFFF2CC) : kPale) : rgb(0x7A7060), Align::Center);
	}
	buttons_.push_back(b);
	return hot;
}

Button &Game::iconButton(Rect r, int id, int arg, bool enabled, bool on)
{
	button(r, id, "", on, true, arg);
	buttons_.back().enabled = enabled;
	return buttons_.back();
}

void Game::slider(Rect r, int id, const std::string &label, float value, float lo, float hi, const std::string &shown)
{
	float size = r.h * 0.42f;
	t_.draw(Font::Body, size, r.x, r.y, label, kPale);
	t_.draw(Font::Bold, size, r.x + r.w, r.y, shown, kAmber, Align::Right);
	float y = r.y + r.h * 0.72f, th = std::max(2.f, 5 * S), k = std::clamp((value - lo) / (hi - lo), 0.f, 1.f);
	r_.rect(r.x, y - th / 2, r.w, th, rgb(0x050403)), r_.rect(r.x, y - th / 2, r.w * k, th, kAmber);
	float d = r.h * 0.19f;
	r_.disc(r.x + r.w * k, y, d + 2 * S, d + 2 * S, rgb(0x1A130A)), r_.disc(r.x + r.w * k, y, d, d, sliderId_ == id ? rgb(0xFFE9A8) : rgb(0xE8C878));
	Button b;
	b.r = { r.x, r.y + r.h * 0.4f, r.w, r.h * 0.6f }, b.id = id;
	buttons_.push_back(b);
}

void Game::toggle(Rect r, int id, const std::string &label, bool on)
{
	Button b;
	b.r = r, b.id = bToggle, b.arg = id;
	buttons_.push_back(b);
	float size = std::min(r.h * 0.55f, 25 * S * (s_.touch ? 1.2f : 1.f)), h = r.h * 0.56f, w = h * 1.9f, x = r.x + r.w - w, y = r.y + (r.h - h) / 2;
	t_.draw(Font::Body, size, r.x, r.y + (r.h - size * 1.2f) / 2, t_.fit(Font::Body, size, label, r.w - w - 10 * S), kPale);
	r_.rect(x, y, w, h, on ? kAmber : rgb(0x5C4A2A)), r_.rect(x + S * 1.5f, y + S * 1.5f, w - S * 3, h - S * 3, on ? rgb(0x4F6B24) : rgb(0x17120C));
	r_.disc(on ? x + w - h / 2 : x + h / 2, y + h / 2, h * 0.36f, h * 0.36f, on ? rgb(0xF4FFD8) : rgb(0x8C7C60));
}

void Game::resIcon(int res, float x, float y, float size) { r_.image(art_->resourceIcon(res), x, y, size, size); }

void Game::costLine(float x, float y, float size, const Cost &c, bool check)
{
	const Player &p = world.players[size_t(me)];
	for (int i = 0; i < kResCount; i++) {
		if (c[size_t(i)] <= 0) continue;
		resIcon(i, x, y - size * 0.12f, size * 1.35f);
		x += size * 1.55f;
		x += t_.draw(Font::Bold, size, x, y, std::to_string(c[size_t(i)]), check && p.res[size_t(i)] < c[size_t(i)] && !p.cheats.freeCost ? kBad : kPale) + size * 0.7f;
	}
}

void Game::drawActionIcon(int icon, Rect r, bool enabled)
{
	Art::Pic p = art_->picture("Panel_Icons.bmp", false);
	if (!p.tex) return;
	float u = float(icon * 32) / float(p.w), du = 32.f / float(p.w), v = enabled ? 0.f : 64.f / float(p.h), dv = 32.f / float(p.h), m = r.w * 0.08f;
	r_.image(p.tex, r.x + m, r.y + m, r.w - m * 2, r.h - m * 2, {}, u, v, u + du, v + dv);
}

void Game::drawHeroFace(Rect r, Color tint)
{
	if (portrait >= 0)
		if (Art::Pic p = art_->picture(fmt("Portrait%02d.bmp", portrait), true, false); p.tex) return r_.image(p.tex, r.x, r.y, r.w, r.w, tint);
	const Player &p = world.players[size_t(me)];
	const int u = rules_.unit(rules_.heroOf(p.race));
	if (u >= 0) art_->portrait(rules_.units[size_t(u)].art, r.x, r.y, r.w, p.color, tint);
}

void Game::drawIcon(Code item, Rect r, bool enabled)
{
	Color tint = enabled ? Color {} : rgb(0x6A6A6A);
	if (item == rules_.heroOf(world.players[size_t(me)].race)) {
		r_.clip(r.x, r.y, r.w, r.h);
		drawHeroFace(r, tint);
		r_.noClip();
		return;
	}
	int team = world.players[size_t(me)].color, u = rules_.unit(item), b = rules_.build(item);
	if (u >= 0 || b >= 0) {
		Code art = u >= 0 ? rules_.units[size_t(u)].art : rules_.builds[size_t(b)].art;
		r_.clip(r.x, r.y, r.w, r.h);
		art_->portrait(art, r.x, r.y, r.w, team, tint);
		r_.noClip();
		return;
	}
	// Pesquisas: a folha de ícones da raça.
	char mine = races()[size_t(world.players[size_t(me)].race)].letter;
	for (int pass = 0; pass < 2; pass++)
		for (const IconRow &row : kResearchIcons) {
			if ((row.race == mine) != (pass == 0)) continue;
			std::string_view all(row.codes);
			for (size_t i = 0; i * 4 < all.size(); i++) {
				if (Code(all.substr(i * 4, 4)) != item) continue;
				Art::Pic p = art_->picture("Powerups" + races()[size_t(raceOf(row.race))].file + ".bmp", false);
				if (!p.tex) continue;
				float n = float(p.w) / 90, k = float(i) / n;
				if (float(i) >= n) continue;
				float v = enabled || p.h < 180 ? 0.f : 0.5f, dv = p.h < 180 ? 1.f : 0.5f;
				r_.image(p.tex, r.x, r.y, r.w, r.h, {}, k, v, k + 1 / n, v + dv);
				return;
			}
		}
	std::string name = rules_.nameOf(item);
	size_t cut = std::min<size_t>(name.size(), 1);
	for (int more = 1; cut < name.size() && ((name[cut] & 0xC0) == 0x80 || more--);) cut++;
	name.resize(cut);
	t_.draw(Font::Title, r.h * 0.45f, r.x + r.w / 2, r.y + r.h * 0.22f, name, enabled ? kAmber : kDim, Align::Center);
}

std::string Game::whyText(Why w, Code missing) const
{
	switch (w) {
	case Why::NeedsBuilding: return fmt(tr("Precisa de: %s", "Requires: %s", "Requiere: %s"), rules_.nameOf(missing).c_str());
	case Why::NeedsResources: return tr("Recursos insuficientes", "Not enough resources", "Recursos insuficientes");
	case Why::NeedsArmy: return tr("Limite do exército atingido", "Army limit reached", "Límite del ejército alcanzado");
	case Why::QueueFull: return tr("Fila cheia", "Queue is full", "Cola llena");
	case Why::Done: return tr("Já feito", "Already done", "Ya hecho");
	case Why::Busy: return tr("Em andamento", "In progress", "En curso");
	case Why::NoPlace: return tr("Sem espaço", "No room", "Sin espacio");
	case Why::Banned: return tr("As opções desta partida não deixam", "Not allowed by this match's options", "Las opciones de esta partida no lo permiten");
	default: return "";
	}
}

void Game::describe(Button &b, Code item, Why why, Code missing)
{
	const Player &p = world.players[size_t(me)];
	b.code = item;
	b.tipTitle = rules_.nameOf(item);
	std::string t = rules_.descOf(item);
	if (int u = rules_.unit(item); u >= 0) {
		const UnitDef &d = rules_.units[size_t(u)];
		t += fmt(tr("\nVida %d   Combate %d   Dano %d (%s)   Armadura %d", "\nLife %d   Combat %d   Damage %d (%s)   Armor %d", "\nVida %d   Combate %d   Daño %d (%s)   Armadura %d"), d.life, d.combat, d.damage, typeName(d.damageType), d.armor);
		if (!d.abilitiesText.empty()) t += "\n" + d.abilitiesText;
	}
	if (int k = rules_.build(item); k >= 0 && rules_.builds[size_t(k)].armyLimit > 0) t += fmt(tr("\nLimite do exército +%d", "\nArmy limit +%d", "\nLímite del ejército +%d"), rules_.builds[size_t(k)].armyLimit);
	t += fmt(tr("\nTempo: %d s", "\nTime: %d s", "\nTiempo: %d s"), rules_.timeOf(p.race, item));
	if (why != Why::Ok) t += "\n!" + whyText(why, missing);
	b.tipText = t;
}

// ---------------------------------------------------------------- barra de cima

void Game::drawTop()
{
	const bool T = s_.touch;
	const Player &p = world.players[size_t(me)];
	const float W = float(r_.width()), h = (T ? 66 : 50) * S, side = float(s_.inset) + 10 * S, size = (T ? 31 : 25) * S, small = (T ? 22 : 18) * S;
	r_.gradient(0, 0, W, h, rgb(0x241C15, 238), rgb(0x100C09, 232));
	r_.rect(0, h - 2 * S, W, 2 * S, kEdge);
	solid_.push_back({ 0, 0, W, h });
	float x = side, ty = (h - size * 1.22f) / 2;
	for (int i = 0; i < kResCount; i++) {
		float ic = h * 0.78f;
		float x0 = x;
		resIcon(i, x, (h - ic) / 2, ic);
		x += ic + 8 * S;
		bool full = p.res[size_t(i)] >= world.stockLimit(me);
		t_.draw(Font::Bold, size, x, ty, std::to_string(p.res[size_t(i)]), full ? rgb(0xFFB040) : kPale);
		x += std::max(t_.width(Font::Bold, size, "0000"), t_.width(Font::Bold, size, std::to_string(p.res[size_t(i)]))) + 6 * S;
		int inc = world.income(me, i);
		t_.draw(Font::Body, small, x, ty + (size - small) * 0.9f, fmt("+%d", inc), inc ? kGood : kDim);
		x += t_.width(Font::Body, small, "+000") + (T ? 20 : 26) * S;
		Button b;
		b.r = { x0, 0, x - x0, h }, b.id = bAllyTip;
		b.tipTitle = resName(i);
		b.tipText = fmt(tr("Renda: %d por minuto\nEstoque máximo: %d (melhore o castelo para aumentar)", "Income: %d per minute\nStorage limit: %d (upgrade the keep to raise it)", "Renta: %d por minuto\nAlmacén máximo: %d (mejora el castillo para ampliarlo)"), inc, world.stockLimit(me));
		buttons_.push_back(b);
	}
	drawActionIcon(2, { x, h * 0.14f, h * 0.72f, h * 0.72f }, true);
	Button army;
	army.r = { x, 0, h + 150 * S, h }, army.id = bAllyTip;
	army.tipTitle = tr("Exército", "Army", "Ejército");
	army.tipText = tr("Tropas em campo e o limite atual. Castelos e melhorias aumentam o limite.", "Troops in the field and the current limit. Keeps and upgrades raise it.", "Tropas en el campo y el límite actual. Los castillos y las mejoras lo aumentan.");
	buttons_.push_back(army);
	x += h * 0.8f;
	t_.draw(Font::Bold, size, x, ty, fmt("%d/%d", p.armies, p.limit), p.armies >= p.limit ? kBad : kPale);

	// À direita: relógio e botões.
	float bs = h - (T ? 8 : 10) * S, bx = W - side, by = (h - bs) / 2 - S; // bx: borda livre, da direita para a esquerda
	auto small3 = [&](int id, const std::string &label, bool on, float w, const char *tipName) {
		Rect r { bx - w, by, w, bs };
		button(r, id, label, on);
		buttons_.back().tipTitle = tipName;
		bx -= w + 6 * S;
		return r;
	};
	Rect m = small3(bMenu, "", panel_ == kMenu, bs * 1.3f, tr("Menu (Esc)", "Menu (Esc)", "Menú (Esc)"));
	for (int i = 0; i < 3; i++) r_.rect(m.x + m.w * 0.28f, m.y + m.h * (0.3f + 0.18f * float(i)), m.w * 0.44f, std::max(2.f, m.h * 0.07f), kPale);
	if (s_.cheatsAllowed) {
		Rect c = small3(bCheatPanel, "", panel_ == kCheats, bs, tr("Trapaças (F10)", "Cheats (F10)", "Trucos (F10)"));
		drawActionIcon(53, c, true);
	}
	small3(bGoals, "!", panel_ == kGoals, bs, tr("Objetivos (F4)", "Objectives (F4)", "Objetivos (F4)"));
	Rect q = small3(bPause, "", paused_, bs, tr("Pausar (P)", "Pause (P)", "Pausar (P)"));
	if (paused_) {
		for (int i = 0; i < 9; i++) r_.rect(q.x + q.w * (0.36f + 0.035f * float(i)), q.y + q.h * (0.27f + 0.0255f * float(i)), q.w * 0.04f, q.h * (0.46f - 0.051f * float(i)), kPale);
	} else r_.rect(q.x + q.w * 0.32f, q.y + q.h * 0.28f, q.w * 0.12f, q.h * 0.44f, kPale), r_.rect(q.x + q.w * 0.56f, q.y + q.h * 0.28f, q.w * 0.12f, q.h * 0.44f, kPale);
	small3(bFaster, "+", false, bs * 0.8f, tr("Mais rápido (+)", "Faster (+)", "Más rápido (+)"));
	const std::string sp = speed_ == std::floor(speed_) ? fmt("%dx", int(speed_)) : fmt("%.1fx", double(speed_));
	const float sw = t_.width(Font::Bold, size, "1.5x") + 8 * S;
	t_.draw(Font::Bold, size, bx - sw / 2, ty, sp, kAmber, Align::Center);
	bx -= sw;
	small3(bSlower, "-", false, bs * 0.8f, tr("Mais devagar (-)", "Slower (-)", "Más lento (-)"));
	t_.draw(Font::Bold, size, bx - 10 * S, ty, clockOf(world.now / kTicksPerSecond), kPale, Align::Right);
	if (s_.showFps) t_.draw(Font::Body, small, W - side, h + 6 * S, fmt("%.0f fps", fps_), kGood, Align::Right);
}

// ---------------------------------------------------------------- minimapa

void Game::drawMinimap()
{
	Rect o { mini_.x - 6 * S, mini_.y - 6 * S, mini_.w + 12 * S, mini_.h + 12 * S };
	frameBox(o);
	solid_.push_back(o);
	r_.image(miniTex_, mini_.x, mini_.y, mini_.w, mini_.h);
	if (!demo && fogTex_) r_.quad(fogTex_, mini_.x, mini_.y, mini_.w, mini_.h, 0, 0, 1, 1, {}, 4);
	const float kx = mini_.w / float(world.w * kCellW), ky = mini_.h / float(world.h * kCellH);
	for (int pass = 0; pass < 2; pass++)
		for (int i : world.alive) {
			const Ent &e = world.ents[size_t(i)];
			bool house = e.kind == Kind::Building;
			if (house != (pass == 0) || e.hidden) continue;
			if (!demo && !world.sees(me, e) && !(house && size_t(i) < looks_.size() && looks_[size_t(i)].id == e.id && looks_[size_t(i)].seen)) continue;
			const bool calls = house && (world.build(e).shrine || world.build(e).shop); // como no original, em branco
			Color c = e.owner == kWild ? rgb(0xC87850) : e.owner == kNeutral ? (calls ? rgb(0xFFFFFF) : house && world.build(e).mine >= 0 ? rgb(0xFFE9A0) : rgb(0xB0A890)) : rgb(kTeamRgb[world.players[e.owner].color]);
			float d = (house ? world.build(e).keep ? 9.f : world.build(e).wall ? 2.5f : 6.f : e.hero ? 7.f : 4.f) * S * (s_.touch ? 1.15f : 1.f);
			float x = mini_.x + float(e.x) / 256 * kx, y = mini_.y + float(e.y) / 256 * ky;
			if (house || e.hero) r_.rect(x - d / 2 - S, y - d / 2 - S, d + 2 * S, d + 2 * S, rgb(0, 200));
			r_.rect(x - d / 2, y - d / 2, d, d, e.hero ? rgb(0xFFFFFF) : c);
			if (e.hero) r_.rect(x - d / 2 + S, y - d / 2 + S, d - 2 * S, d - 2 * S, c);
		}
	for (const Chest &c : world.chests)
		if (demo || world.knows(me, c.cx, c.cy)) {
			const float d = 5 * S, cx = mini_.x + float(c.cx * kCellW) * kx, cy = mini_.y + float(c.cy * kCellH) * ky;
			r_.disc(cx, cy, d + S, d + S, rgb(0, 200)), r_.disc(cx, cy, d, d, rgb(0xFFD23C));
		}
	// A parte do mapa que está na tela.
	r_.clip(mini_.x, mini_.y, mini_.w, mini_.h);
	if (world.script.arrowX >= 0) {
		const float k = float(std::fmod(real_, 1.2) / 1.2);
		r_.ring(mini_.x + float(world.script.arrowX * kCellW) * kx, mini_.y + float(world.script.arrowY * kCellH) * ky, 30 * S * (1 - k) + 4 * S, 30 * S * (1 - k) + 4 * S, 2.5f * S, rgb(0xFFE060));
	}
	float x = mini_.x + camX_ * kx, y = mini_.y + camY_ * ky, w = float(r_.width()) / zoom() * kx, h = float(r_.height()) / zoom() * ky, e = std::max(1.f, 1.6f * S);
	r_.rect(x, y, w, e, rgb(0xFFFFFF, 220)), r_.rect(x, y + h - e, w, e, rgb(0xFFFFFF, 220)), r_.rect(x, y, e, h, rgb(0xFFFFFF, 220)), r_.rect(x + w - e, y, e, h, rgb(0xFFFFFF, 220));
	for (const Message &m : messages_)
		if (m.x >= 0 && m.age < 3) {
			float k = float(std::fmod(m.age, 1.0));
			r_.ring(mini_.x + float(m.x) / 256 * kx, mini_.y + float(m.y) / 256 * ky, 26 * S * (1 - k), 26 * S * (1 - k), 2 * S, m.color);
		}
	r_.noClip();
}

// ---------------------------------------------------------------- seleção

void Game::drawSelection()
{
	selBox_ = {};
	if (selection_.empty()) return;
	const bool T = s_.touch;
	const float H = float(r_.height()), h = (T ? 200 : 186) * S, x0 = mini_.x + mini_.w + 18 * S, right = cmdBox_.w > 0 ? cmdBox_.x - 12 * S : float(r_.width()) - float(s_.inset) - 10 * S;
	Rect r { x0, H - h - 10 * S, std::min(right - x0, (T ? 860 : 800) * S), h };
	if (r.w < 260 * S) return;
	selBox_ = r;
	frameBox(r);
	solid_.push_back(r);
	{ // soltar a seleção
		const float c = (T ? 66 : 40) * S;
		const Rect q { r.x + r.w - c - 8 * S, r.y + 8 * S, c, c };
		button(q, bDeselect, "");
		buttons_.back().tipTitle = tr("Soltar a seleção", "Deselect", "Soltar la selección");
		buttons_.back().tipText = tr("Deixa de comandar estas tropas. Elas seguem a ordem que já tinham.", "Stops commanding these troops. They carry on with the order they had.", "Deja de mandar a estas tropas. Siguen con la orden que tenían.");
		const float m = c * 0.32f, th = std::max(2.f, c * 0.07f);
		r_.line(q.x + m, q.y + m, q.x + c - m, q.y + c - m, th, kPale), r_.line(q.x + m, q.y + c - m, q.x + c - m, q.y + m, th, kPale);
		r.w -= c + 6 * S;
	}
	const float pad = 12 * S, big = (T ? 28 : 25) * S, mid = (T ? 23 : 20) * S;
	float x = r.x + pad, y = r.y + pad;

	if (selection_.size() > 1) {
		// Agrupa por tipo quando não cabe um por um.
		float c = (T ? 84 : 78) * S, g = 6 * S;
		int cols = std::max(1, int((r.w - pad * 2 + g) / (c + g))), rows = std::max(1, int((h - pad * 2 + g) / (c + g)));
		bool each = int(selection_.size()) <= cols * rows;
		std::vector<std::pair<EntId, int>> cells;
		if (each)
			for (EntId id : selection_) cells.emplace_back(id, 1);
		else {
			std::map<Code, size_t> at;
			for (EntId id : selection_) {
				Code k = world.codeOf(*world.get(id));
				auto [it, fresh] = at.emplace(k, cells.size());
				if (fresh) cells.emplace_back(id, 1);
				else cells[it->second].second++;
			}
		}
		for (size_t i = 0; i < cells.size() && int(i) < cols * rows; i++) {
			const Ent &e = *world.get(cells[i].first);
			Rect q { x + float(int(i) % cols) * (c + g), y + float(int(i) / cols) * (c + g), c, c };
			iconButton(q, bOne, int(cells[i].first), true);
			buttons_.back().code = each ? Code() : world.codeOf(e);
			buttons_.back().tipTitle = rules_.nameOf(world.codeOf(e));
			Rect in { q.x + 3 * S, q.y + 3 * S, q.w - 6 * S, q.h - 6 * S };
			drawIcon(world.codeOf(e), in, true);
			if (each) {
				float k = float(e.hp) / float(std::max(1, e.maxHp));
				bar({ in.x, in.y + in.h - 8 * S, in.w, 8 * S }, k, k > 0.6f ? rgb(0x3BD84A) : k > 0.3f ? rgb(0xF0C030) : rgb(0xE83828));
				if (e.level > 0) t_.draw(Font::Bold, 17 * S, in.x + 3 * S, in.y, std::to_string(e.level), kAmber);
			} else t_.draw(Font::Bold, 24 * S, in.x + in.w - 3 * S, in.y + in.h - 28 * S, fmt("x%d", cells[i].second), rgb(0xFFFFFF), Align::Right);
		}
		return;
	}

	const Ent *ep = world.get(selection_[0]);
	if (!ep) return;
	const Ent &e = *ep;
	const bool mine = e.owner == me;
	const Code code = world.codeOf(e);
	const float ps = h - pad * 2;
	Rect pr { x, y, ps, ps };
	r_.rect(pr.x - S, pr.y - S, pr.w + 2 * S, pr.h + 2 * S, kEdge), r_.gradient(pr.x, pr.y, pr.w, pr.h, rgb(0x3A3228), rgb(0x14100C));
	r_.clip(pr.x, pr.y, pr.w, pr.h);
	Code art = e.kind == Kind::Unit ? world.unit(e).art : world.build(e).art;
	if (e.hero && mine) drawHeroFace(pr);
	else art_->portrait(art, pr.x, pr.y, pr.w, e.owner >= kNeutral ? 8 : world.players[e.owner].color);
	r_.noClip();
	x += ps + 16 * S;
	const float w = r.x + r.w - pad - x;
	std::string name = titleName(e);
	std::string who = e.owner == kNeutral ? tr("Neutro", "Neutral", "Neutral") : e.owner == kWild ? tr("Selvagem", "Wild", "Salvaje") : mine ? "" : world.players[e.owner].name;
	float ww = who.empty() ? 0 : t_.draw(Font::Body, mid, x + w, y + 4 * S, who, e.owner >= kNeutral ? kDim : rgb(kTeamRgb[world.players[e.owner].color]), Align::Right);
	if (e.kind == Kind::Unit) name += fmt(tr("  nível %d", "  level %d", "  nivel %d"), e.level);
	t_.draw(Font::Title, big, x, y - 2 * S, t_.fit(Font::Title, big, name, w - ww - 10 * S), kAmber);
	y += big * 1.3f;
	float bw = std::min(w, 340 * S), bh = 17 * S, k = float(e.hp) / float(std::max(1, e.maxHp));
	bar({ x, y, bw, bh }, k, k > 0.6f ? rgb(0x3BD84A) : k > 0.3f ? rgb(0xF0C030) : rgb(0xE83828));
	t_.draw(Font::Bold, 15 * S, x + bw / 2, y - S * 0.5f, fmt("%d / %d", e.hp, e.maxHp), rgb(0xFFFFFF), Align::Center);
	float ex = x + bw + 16 * S;
	if (e.hero && e.maxMana) {
		float mw = std::min(bw, x + w - ex);
		if (mw > 80 * S) {
			bar({ ex, y, mw, bh }, float(e.mana) / float(e.maxMana), rgb(0x4A7CFF));
			t_.draw(Font::Bold, 15 * S, ex + mw / 2, y - S * 0.5f, fmt("%d / %d", e.mana, e.maxMana), rgb(0xFFFFFF), Align::Center);
		}
	}
	y += bh + 8 * S;

	auto stat = [&](float sx, float sy, const char *label, const std::string &v) {
		float lw = t_.draw(Font::Body, mid, sx, sy, label, kDim);
		t_.draw(Font::Bold, mid, sx + lw + 7 * S, sy, v, kPale);
	};
	if (e.kind == Kind::Unit) {
		const float col = std::min(w / 3, 230 * S), row = mid * 1.3f;
		stat(x, y, tr("Combate", "Combat", "Combate"), std::to_string(world.combatOf(e)));
		stat(x + col, y, tr("Armadura", "Armor", "Armadura"), std::to_string(world.armorOf(e)));
		stat(x + col * 2, y, tr("Velocidade", "Speed", "Velocidad"), std::to_string(world.speedOf(e)));
		y += row;
		stat(x, y, tr("Dano", "Damage", "Daño"), fmt("%d %s", world.damageOf(e), typeName(world.typeOf(e))));
		stat(x + col + 40 * S, y, tr("Alcance", "Range", "Alcance"), world.rangeOf(e) ? std::to_string(world.rangeOf(e)) : tr("corpo a corpo", "melee", "cuerpo a cuerpo"));
		y += row;
		int need = e.hero ? world.heroXp(e.level) : world.levelXp(e.level + 1), from = e.hero ? (e.level > 1 ? world.heroXp(e.level - 1) : 0) : world.levelXp(e.level);
		const bool spend = mine && e.hero && e.points > 0 && w > 420 * S;
		const std::string deeds = fmt(tr("%d exp.   %d abates", "%d xp   %d kills", "%d exp.   %d bajas"), e.xp, e.kills);
		// A barra cede lugar ao texto, que não pode entrar embaixo do botão dos atributos.
		float xw = std::min({ w * 0.45f, 230 * S, std::max(40 * S, w - (spend ? 200 * S : 0) - t_.width(Font::Body, mid, deeds) - 10 * S) });
		bar({ x, y + 5 * S, xw, 12 * S }, need > from ? float(e.xp - from) / float(need - from) : 1, rgb(0xE8C040));
		t_.draw(Font::Body, mid, x + xw + 10 * S, y - S, deeds, kDim);
		std::string flags;
		if (world.has(e, stPoison)) flags += tr("envenenado ", "poisoned ", "envenenado ");
		if (world.has(e, stDisease)) flags += tr("doente ", "diseased ", "enfermo ");
		if (world.has(e, stFrozen)) flags += tr("congelado ", "frozen ", "congelado ");
		if (world.has(e, stTerror) || world.has(e, stFear)) flags += tr("apavorado ", "terrified ", "aterrado ");
		if (world.has(e, stFury)) flags += tr("furioso ", "furious ", "furioso ");
		if (!flags.empty()) t_.draw(Font::Bold, mid, x + w, y - S, flags, kBad, Align::Right);
		else if (spend) {
			button({ x + w - 190 * S, y - 3 * S, 190 * S, (T ? 46 : 36) * S }, bHeroPanel, fmt(tr("Atributos +%d", "Attributes +%d", "Atributos +%d"), e.points), true);
		}
		return;
	}
	const BuildDef &b = world.build(e);
	if (b.shrine || b.shop) {
		const bool near = b.shop && world.shopOf(me) == &e;
		std::string s;
		if (b.shop) s = near ? tr("O herói está na porta: a loja está aberta.", "Your hero is at the door: the shop is open.", "Tu héroe está en la puerta: la tienda está abierta.") : tr("Mande o herói até aqui para comprar e vender itens e poções.", "Send your hero here to buy and sell items and potions.", "Envía aquí a tu héroe para comprar y vender objetos y pociones.");
		else if (!world.options().quests) s = tr("Nesta partida os santuários não dão missões.", "Shrines give no quests in this match.", "En esta partida los santuarios no dan misiones.");
		else if (world.players[size_t(me)].quest.house == e.id && world.questOf(me)) s = tr("Foi daqui que veio a missão do seu herói. Volte com ela cumprida para receber a recompensa.", "Your hero's quest came from here. Return once it is fulfilled to get the reward.", "De aquí salió la misión de tu héroe. Vuelve con ella cumplida para recibir la recompensa.");
		else if (e.rest > world.now) s = fmt(tr("Ninguém aqui por enquanto: abre de novo em %s.", "Nobody here for now: opens again in %s.", "Nadie aquí por ahora: abre de nuevo en %s."), clockOf((e.rest - world.now) / kTicksPerSecond).c_str());
		else s = tr("Mande o herói até aqui: alguém pode ter uma missão, com recompensa.", "Send your hero here: someone may have a quest, with a reward.", "Envía aquí a tu héroe: alguien puede tener una misión, con recompensa.");
		for (const std::string &l : t_.wrap(Font::Body, mid, s, w)) t_.draw(Font::Body, mid, x, y, l, kPale), y += mid * 1.25f;
		if (near) button({ x, y + 6 * S, 220 * S, (T ? 52 : 40) * S }, bShopOpen, tr("Abrir a loja", "Open the shop", "Abrir la tienda"), true);
		return;
	}
	if (!e.built) {
		t_.draw(Font::Body, mid, x, y, fmt(tr("Em construção: %d%%", "Under construction: %d%%", "En construcción: %d%%"), int(i64(e.progress) * 100 / std::max(1, e.work))), kPale);
		bar({ x, y + mid * 1.4f, std::min(w, 420 * S), 14 * S }, float(e.progress) / float(std::max(1, e.work)), rgb(0xE8C060));
		return;
	}
	if (b.mine >= 0) {
		int per = b.mineLevel == 0 ? 30 : b.mineLevel == 1 ? 60 : 120;
		t_.draw(Font::Body, mid, x, y, fmt(tr("Produz %s: %d por minuto", "Produces %s: %d per minute", "Produce %s: %d por minuto"), resName(b.mine), per), kPale);
		y += mid * 1.35f;
		t_.draw(Font::Body, mid, x, y, e.owner == me ? fmt(tr("Construtores dentro: %d (cada um aumenta a renda)", "Builders inside: %d (each one raises income)", "Constructores dentro: %d (cada uno aumenta la renta)"), int(e.guests.size())) : std::string(tr("Mande um herói ou general converter", "Send a hero or general to convert it", "Envía un héroe o general a convertirla")), kDim);
		return;
	}
	if (mine && !e.items.empty()) {
		float c = std::min((T ? 78 : 66) * S, r.y + r.h - pad - y - mid * 1.2f);
		const QueueItem &q0 = e.items[0];
		t_.draw(Font::Body, mid, x, y - 2 * S, t_.fit(Font::Body, mid, fmt("%s  %d%%", rules_.nameOf(q0.code).c_str(), 100 - int(i64(q0.left) * 100 / std::max(1, q0.total))), w), kPale);
		y += mid * 1.25f;
		for (size_t i = 0; i < e.items.size(); i++) {
			Rect q { x + float(i) * (c + 6 * S), y, c, c };
			if (q.x + c > r.x + r.w - pad) break;
			iconButton(q, bQueue, int(i), true, i == 0);
			buttons_.back().tipTitle = rules_.nameOf(e.items[i].code);
			buttons_.back().tipText = tr("Toque ou clique para cancelar e receber os recursos de volta.", "Tap or click to cancel and get the resources back.", "Toca o haz clic para cancelar y recuperar los recursos.");
			drawIcon(e.items[i].code, { q.x + 3 * S, q.y + 3 * S, c - 6 * S, c - 6 * S }, true);
			if (i == 0) bar({ q.x + 3 * S, q.y + c - 11 * S, c - 6 * S, 8 * S }, 1 - float(q0.left) / float(std::max(1, q0.total)), rgb(0x60B0FF));
		}
		return;
	}
	const float col = std::min(w / 3, 210 * S);
	stat(x, y, tr("Armadura", "Armor", "Armadura"), std::to_string(world.armorOf(e)));
	if (b.damage > 0) stat(x + col, y, tr("Dano", "Damage", "Daño"), std::to_string(world.damageOf(e))), stat(x + col * 2, y, tr("Alcance", "Range", "Alcance"), std::to_string(world.rangeOf(e)));
	else if (b.armyLimit) stat(x + col, y, tr("Exército", "Army", "Ejército"), fmt("+%d", b.armyLimit));
	y += mid * 1.35f;
	for (const std::string &l : t_.wrap(Font::Body, mid * 0.95f, rules_.descOf(code), w)) {
		if (y + mid > r.y + r.h - pad * 0.6f) break;
		t_.draw(Font::Body, mid * 0.95f, x, y, l, kDim);
		y += mid * 1.15f;
	}
}

// ---------------------------------------------------------------- comandos

void Game::drawCommands()
{
	cmdBox_ = {};
	Ent *e = lead();
	if (!e) return;
	struct Cell {
		Button b;
		int icon = -1;
		Code item;
		bool on = false, again = false; // again: o prédio repete esta tropa
		float wait = 0;
	};
	std::vector<Cell> cells;
	auto act = [&](int id, int icon, const char *title, const char *text, bool on = false, int arg = 0) {
		Cell c;
		c.b.id = id, c.b.arg = arg, c.b.tipTitle = title, c.b.tipText = text;
		c.icon = icon, c.on = on;
		cells.push_back(c);
	};
	const Player &p = world.players[size_t(me)];
	if (e->kind == Kind::Unit) {
		bool builder = false, raiser = false, converter = false; // o herói constrói, menos torre e muro
		for (EntId id : selection_)
			if (const Ent *u = world.get(id); u && u->owner == me && u->kind == Kind::Unit) builder |= (world.unit(*u).abilities & kBuilder) != 0, raiser |= world.raises(*u), converter |= (world.unit(*u).abilities & kConverter) != 0;
		raiser &= world.script.goal != Goal::Pitched; // na batalha campal ninguém constrói
		if (menu_ == kFormMenu) {
			for (int i = 0; i < int(Form::kCount); i++) {
				const Choice f = formInfo(Form(i));
				act(bForm, f.icon, f.name, f.text, form_ == Form(i), i);
			}
			act(bFormTurn, 41, tr("Girar para a esquerda", "Turn left", "Girar a la izquierda"), tr("Muda para onde o grupo fica virado ao chegar.", "Changes which way the group faces on arrival.", "Cambia hacia dónde mira el grupo al llegar."), formTurn_ >= 4, -1);
			act(bFormTurn, 42, tr("Girar para a direita", "Turn right", "Girar a la derecha"), tr("Muda para onde o grupo fica virado ao chegar.", "Changes which way the group faces on arrival.", "Cambia hacia dónde mira el grupo al llegar."), formTurn_ > 0 && formTurn_ < 5, 1);
			act(bTogether, 3, tr("Andar juntos", "Stay together", "Ir juntos"), tr("O grupo anda no passo do mais lento.", "The group moves at the pace of its slowest member.", "El grupo va al paso del más lento."), together_);
			act(bBack, 15, tr("Voltar", "Back", "Volver"), "");
		} else if (menu_ == kMoodMenu) {
			for (int i = 0; i < int(Mood::kCount); i++) {
				const Choice m = moodInfo(Mood(i));
				act(bMood, m.icon, m.name, m.text, e->mood == Mood(i), i);
			}
			act(bGuard, 4, tr("Guardar", "Guard", "Proteger"), tr("Escolha uma tropa ou um prédio seu: o grupo acompanha e luta por ele.\nTecla G", "Pick one of your troops or buildings: the group follows it and fights for it.\nG key", "Elige una tropa o un edificio tuyo: el grupo lo acompaña y lucha por él.\nTecla G"), mode_ == kAimGuard);
			act(bBack, 15, tr("Voltar", "Back", "Volver"), "");
		} else if (menu_ == kBuildMenu && raiser) {
			for (const BuildOption &o : world.buildMenu(me)) {
				if (!builder && (o.tower || o.wall)) continue;
				Cell c;
				Code missing;
				Why why = world.canBuild(me, o.code, &missing);
				c.b.id = bBuildItem, c.b.enabled = why == Why::Ok || why == Why::NeedsResources;
				describe(c.b, o.code, why, missing);
				c.item = o.code, c.on = placing_ == o.code && mode_ != kNormal;
				if (why == Why::NeedsResources) c.wait = -1;
				cells.push_back(c);
			}
			act(bBack, 15, tr("Voltar", "Back", "Volver"), "");
		} else if (menu_ == kSpellMenu && e->hero) {
			for (int i = 0; i < kSpellCount; i++) {
				if (!world.learned(*e, i)) continue;
				const SpellInfo &s = kSpellInfo[i];
				const int price = world.manaCost(*e, i);
				act(bSpell, kSpellIcons[i], spellName(i), "", mode_ == kAimSpell && aimSpell_ == i, i);
				Cell &c = cells.back();
				int left = std::max(0, e->ready[size_t(i)] - world.now);
				c.b.enabled = p.cheats.mana || (e->mana >= price && left == 0);
				c.wait = float(left) / float(secs(s.cooldown));
				c.b.tipText = std::string(spellText(i)) + fmt(tr("\nMana %d   Recarga %d s", "\nMana %d   Cooldown %d s", "\nManá %d   Recarga %d s"), price, s.cooldown);
				if (left) c.b.tipText += fmt(tr("\n!Pronta em %d s", "\n!Ready in %d s", "\n!Lista en %d s"), left / kTicksPerSecond + 1);
				else if (!c.b.enabled) c.b.tipText += tr("\n!Mana insuficiente", "\n!Not enough mana", "\n!Maná insuficiente");
			}
			act(bBack, 15, tr("Voltar", "Back", "Volver"), "");
		} else {
			act(bMove, 1, tr("Mover", "Move", "Mover"), tr("Vai até o ponto sem parar para lutar.", "Goes to the spot without stopping to fight.", "Va al punto sin detenerse a luchar."), mode_ == kAimMove);
			act(bAttack, 2, tr("Atacar", "Attack", "Atacar"), tr("Ataca o alvo, ou avança até o ponto lutando com quem aparecer.", "Attacks the target, or advances fighting anyone in the way.", "Ataca al objetivo, o avanza luchando con quien aparezca."), mode_ == kAimAttack);
			act(bPatrol, 3, tr("Patrulhar", "Patrol", "Patrullar"), tr("Anda entre dois pontos e ataca invasores.", "Walks between two points and attacks intruders.", "Camina entre dos puntos y ataca intrusos."), mode_ == kAimPatrol);
			act(bHold, 0, tr("Manter posição", "Hold position", "Mantener posición"), tr("Luta sem sair do lugar.", "Fights without leaving the spot.", "Lucha sin moverse."));
			if (raiser) {
				act(bBuildMenu, 16, tr("Construir", "Build", "Construir"), tr("Abre a lista de prédios da raça.", "Opens the race's buildings.", "Abre los edificios de la raza."));
				if (builder) act(bRepair, 24, tr("Reparar", "Repair", "Reparar"), tr("Conserta um prédio ou ajuda numa obra.", "Repairs a building or helps with construction.", "Repara un edificio o ayuda en una obra."), mode_ == kAimRepair);
			}
			if (converter) act(bConvertCmd, 5, tr("Converter", "Convert", "Convertir"), tr("Converte tudo o que estiver no raio de comando; sem nada no raio, escolha um alvo. Torres e muros não se convertem.\nCtrl+C", "Converts everything inside the command radius; with nothing in it, pick a target. Towers and walls can't be converted.\nCtrl+C", "Convierte todo lo que esté en el radio de mando; si no hay nada, elige un objetivo. Torres y muros no se convierten.\nCtrl+C"), mode_ == kAimConvert);
			if (converter) act(bRadius, -1, tr("Raio de comando", "Command radius", "Radio de mando"), tr("Mostra até onde vai o comando: as tropas dentro dele lutam melhor.\nTecla R", "Shows how far the command reaches: troops inside it fight better.\nR key", "Muestra hasta dónde llega el mando: las tropas dentro luchan mejor.\nTecla R"), radius_);
			act(bEnterCmd, 14, tr("Entrar", "Enter", "Entrar"), tr("Entra numa mina, torre ou guarnição.", "Enters a mine, tower or garrison.", "Entra en una mina, torre o guarnición."), mode_ == kAimEnter);
			if (e->hero) {
				act(bSpellMenu, 7, tr("Magias", "Spells", "Hechizos"), tr("Abre as magias do herói.", "Opens the hero's spells.", "Abre los hechizos del héroe."));
				act(bHeroPanel, 46, tr("Herói", "Hero", "Héroe"), tr("Atributos e progresso do herói.", "Hero attributes and progress.", "Atributos y progreso del héroe."), e->points > 0);
				act(bBag, 19, tr("Inventário", "Inventory", "Inventario"), tr("Itens vestidos, mochila e poções do herói.\nTecla I", "Worn items, bag and potions of the hero.\nI key", "Objetos puestos, mochila y pociones del héroe.\nTecla I"));
			}
			const Choice f = formInfo(form_), m = moodInfo(e->mood);
			act(bFormMenu, f.icon, tr("Formação", "Formation", "Formación"), "");
			cells.back().b.tipText = fmt(tr("Como o grupo se arruma ao chegar. Agora: %s.", "How the group lines up on arrival. Now: %s.", "Cómo se ordena el grupo al llegar. Ahora: %s."), f.name);
			act(bMoodMenu, e->mood == Mood::Standard ? 10 : m.icon, tr("Atitude", "Attitude", "Actitud"), "");
			cells.back().b.tipText = fmt(tr("Como a tropa parada reage ao inimigo, e a guarda. Agora: %s.", "How idle troops react to the enemy, and guarding. Now: %s.", "Cómo reacciona la tropa parada ante el enemigo, y la guardia. Ahora: %s."), m.name);
			if (!e->hero) act(bDemolish, 53, tr("Dispensar", "Dismiss", "Despedir"), tr("Remove as tropas selecionadas.", "Removes the selected troops.", "Elimina las tropas seleccionadas."));
		}
	} else {
		bool trades = false, trains = false;
		if (e->built) {
			for (const ProductItem &it : world.menuOf(*e)) {
				Code missing;
				Why why = world.canMake(me, *e, it.code, &missing);
				if (it.code == Code("PTRA") && why == Why::Done) trades = true;
				if (why == Why::Done && it.kind == kItemResearch) continue;
				Cell c;
				c.b.id = bProduce, c.b.enabled = why == Why::Ok || why == Why::NeedsResources || why == Why::NeedsArmy;
				describe(c.b, it.code, why, missing);
				c.item = it.code;
				if (why == Why::NeedsResources || why == Why::NeedsArmy) c.wait = -1;
				for (const QueueItem &q : e->items)
					if (q.code == it.code) c.on = true;
				c.again = e->loop && e->loop == it.code;
				trains |= it.kind == kItemUnit;
				cells.push_back(c);
			}
			if (trains) {
				act(bLoop, 22, tr("Produção contínua", "Continuous production", "Producción continua"), "", e->loop || loopPick_);
				cells.back().b.tipText = e->loop ? fmt(tr("Repetindo: %s. Toque para parar.", "Repeating: %s. Press to stop.", "Repitiendo: %s. Pulsa para parar."), rules_.nameOf(e->loop).c_str())
					: std::string(tr("Escolha a tropa que este prédio vai treinar sem parar, enquanto houver recursos. Com o mouse, o botão direito na tropa faz o mesmo.", "Pick the troop this building will train nonstop while resources last. With the mouse, right-click the troop to do the same.", "Elige la tropa que este edificio entrenará sin parar mientras haya recursos. Con el ratón, el botón derecho en la tropa hace lo mismo."));
			}
			act(bRally, 5, tr("Ponto de reunião", "Rally point", "Punto de reunión"), tr("Para onde vão as tropas novas.", "Where new troops go.", "Adónde van las tropas nuevas."), mode_ == kAimRally);
			if (!e->guests.empty()) act(bEject, 15, tr("Esvaziar", "Unload", "Vaciar"), tr("Quem está dentro sai.", "Everyone inside comes out.", "Todos los de dentro salen."));
			if (trades) act(bPanel, 28, tr("Comércio", "Trade", "Comercio"), tr("Troca um recurso por outro.", "Trades one resource for another.", "Cambia un recurso por otro."), false, kTrade);
			if (world.build(*e).mine < 0 && (e->hp < e->maxHp || e->mend)) {
				act(bMend, 24, tr("Consertar depressa", "Repair quickly", "Reparar rápido"), tr("O próprio prédio se conserta, gastando mais recursos.", "The building repairs itself, spending more resources.", "El propio edificio se repara, gastando más recursos."), e->mend == 2, 2);
				act(bMend, 16, tr("Consertar devagar", "Repair slowly", "Reparar despacio"), tr("O próprio prédio se conserta aos poucos, gastando menos.", "The building repairs itself little by little, spending less.", "El propio edificio se repara poco a poco, gastando menos."), e->mend == 1, 1);
			}
		}
		act(bDemolish, 53, e->built && world.build(*e).mine >= 0 ? tr("Abandonar", "Abandon", "Abandonar") : tr("Demolir", "Demolish", "Demoler"), tr("Não dá para desfazer.", "This can't be undone.", "No se puede deshacer."));
	}

	const bool T = s_.touch;
	const float c = (T ? 104 : 80) * S, g = 6 * S, pad = 10 * S;
	const int rows = 3, cols = std::max(4, (int(cells.size()) + rows - 1) / rows);
	const float w = float(cols) * (c + g) - g + pad * 2, h = float(rows) * (c + g) - g + pad * 2;
	cmdBox_ = { float(r_.width()) - float(s_.inset) - 10 * S - w, float(r_.height()) - h - 10 * S, w, h };
	frameBox(cmdBox_);
	solid_.push_back(cmdBox_);
	// O R fica de fora: mostra o raio de comando e vira a construção.
	static const char *const keys[] = { "QWETYUI", "ASDFGHJ", "ZXCVBNM" };
	for (int i = 0; i < rows * cols; i++) {
		Rect q { cmdBox_.x + pad + float(i % cols) * (c + g), cmdBox_.y + pad + float(i / cols) * (c + g), c, c };
		if (size_t(i) >= cells.size()) {
			r_.rect(q.x, q.y, q.w, q.h, rgb(0x000000, 70));
			continue;
		}
		Cell &cell = cells[size_t(i)];
		iconButton(q, cell.b.id, cell.b.arg, cell.b.enabled, cell.on);
		Button &b = buttons_.back();
		b.code = cell.b.code, b.tipTitle = cell.b.tipTitle, b.tipText = cell.b.tipText;
		Rect in { q.x + 3 * S, q.y + 3 * S, c - 6 * S, c - 6 * S };
		if (cell.item) drawIcon(cell.item, in, cell.b.enabled);
		else if (cell.b.id == bBag) drawBagIcon(in);
		else if (cell.icon < 0) { // sem desenho no jogo original: o próprio anel
			const float cx = in.x + in.w / 2, cy = in.y + in.h / 2;
			r_.disc(cx, cy, in.w * 0.44f, in.h * 0.33f, rgb(0xFFD870, 50));
			r_.ring(cx, cy, in.w * 0.44f, in.h * 0.33f, 3 * S, rgb(0xFFD870));
			r_.disc(cx, cy, in.w * 0.1f, in.h * 0.1f, kPale);
		} else drawActionIcon(cell.icon, in, cell.b.enabled);
		if (cell.again) drawActionIcon(22, { in.x + in.w * 0.5f, in.y + in.h * 0.5f, in.w * 0.5f, in.h * 0.5f }, true);
		if (cell.wait > 0) r_.rect(in.x, in.y + in.h * (1 - cell.wait), in.w, in.h * cell.wait, rgb(0x000000, 150));
		if (cell.wait < 0) r_.rect(in.x, in.y, in.w, in.h, rgb(0x600000, 90));
		if (cell.item && cell.b.id == bProduce && (rules_.build(cell.item) >= 0)) { // seta: melhoria de nível
			for (int k = 0; k < 6; k++) r_.rect(in.x + in.w - (20 - float(k)) * S, in.y + (14 - float(k) * 2) * S, (12 - float(k) * 2) * S, 2 * S, kAmber);
			r_.rect(in.x + in.w - 17 * S, in.y + 15 * S, 6 * S, 8 * S, kAmber);
		}
		if (i % cols < 7) b.hotkey = SDLK_a + (keys[i / cols][i % cols] - 'A');
		if (!T && i % cols < 7) t_.draw(Font::Bold, 15 * S, q.x + 5 * S, q.y + 2 * S, std::string(1, keys[i / cols][i % cols]), rgb(0xFFFFFF, 150));
	}
}

void Game::drawTouchKeys()
{
	if (!s_.touch) return;
	const float c = 96 * S, g = 9 * S, x = float(s_.inset) + 12 * S;
	float y = 84 * S;
	const bool aiming = mode_ != kNormal;
	auto one = [&](int id, int icon, bool on, const char *title, const char *text, Code face = {}) {
		Rect q { x, y, c, c };
		iconButton(q, id, 0, true, on);
		buttons_.back().tipTitle = title, buttons_.back().tipText = text;
		Rect in { q.x + 4 * S, q.y + 4 * S, c - 8 * S, c - 8 * S };
		if (face) drawIcon(face, in, true);
		else if (icon >= 0) drawActionIcon(icon, in, true);
		y += c + g;
		return in;
	};
	const Player &p = world.players[size_t(me)];
	if (p.hero || p.heroBack) {
		const Ent *h = world.get(p.hero);
		Rect q = one(bHeroKey, -1, false, tr("Herói", "Hero", "Héroe"), tr("Seleciona o herói. Com ele já selecionado, leva a câmera até ele.", "Selects the hero. If already selected, moves the camera there.", "Selecciona al héroe. Si ya está seleccionado, lleva la cámara hasta él."), rules_.heroOf(p.race));
		if (h) bar({ q.x, q.y + q.h - 10 * S, q.w, 10 * S }, float(h->hp) / float(std::max(1, h->maxHp)), rgb(0x3BD84A));
		else {
			r_.rect(q.x, q.y, q.w, q.h, rgb(0, 170));
			t_.draw(Font::Bold, 34 * S, q.x + q.w / 2, q.y + q.h * 0.28f, std::to_string(std::max(0, p.heroBack - world.now) / kTicksPerSecond), kPale, Align::Center);
		}
	}
	int idle = 0;
	for (int i : world.alive) {
		const Ent &e = world.ents[size_t(i)];
		if (e.owner == me && e.kind == Kind::Unit && !e.hidden && (world.unit(e).abilities & kBuilder) && e.order.act == Act::Idle) idle++;
	}
	Rect q = one(bIdle, -1, false, tr("Construtor livre", "Idle builder", "Constructor libre"), tr("Vai até o próximo construtor parado. O número diz quantos há.", "Goes to the next idle builder. The number tells how many there are.", "Va al siguiente constructor parado. El número dice cuántos hay."), rules_.builderOf(p.race));
	if (idle) t_.draw(Font::Bold, 32 * S, q.x + q.w - 4 * S, q.y + q.h - 36 * S, std::to_string(idle), kAmber, Align::Right);
	one(bArmy, 2, false, tr("Todo o exército", "Whole army", "Todo el ejército"), tr("Seleciona todas as tropas, menos os construtores.", "Selects every troop except builders.", "Selecciona todas las tropas menos los constructores."));
	q = one(bBox, -1, boxMode_, tr("Selecionar em caixa", "Box select", "Selección en caja"), tr("Ligue e arraste o dedo em volta das tropas.", "Turn it on and drag your finger around the troops.", "Actívalo y arrastra el dedo alrededor de las tropas."));
	float e = 3 * S, m = q.w * 0.2f;
	for (int i = 0; i < 4; i++) {
		float d = (q.w - m * 2) / 4 * float(i) + e, l = q.w * 0.09f;
		r_.rect(q.x + m + d, q.y + m, l, e, kPale), r_.rect(q.x + m + d, q.y + q.h - m, l, e, kPale), r_.rect(q.x + m, q.y + m + d, e, l, kPale), r_.rect(q.x + q.w - m, q.y + m + d, e, l, kPale);
	}
	// Só cabe se houver altura entre a barra e o minimapa.
	if (y + c < belt_.y - 10 * S) {
		q = one(bAdd, -1, addMode_, tr("Somar à seleção", "Add to selection", "Sumar a la selección"), tr("Ligado: tocar numa tropa a junta ao grupo (ou a tira dele), e as ordens entram na fila, uma depois da outra.", "On: tapping a troop joins it to the group (or removes it), and orders are queued, one after another.", "Activado: tocar una tropa la une al grupo (o la quita), y las órdenes van a la cola, una tras otra."));
		r_.rect(q.x + q.w * 0.25f, q.y + q.h * 0.46f, q.w * 0.5f, q.h * 0.08f, kPale), r_.rect(q.x + q.w * 0.46f, q.y + q.h * 0.25f, q.w * 0.08f, q.h * 0.5f, kPale);
	}
	if (aiming) {
		float bw = 230 * S, bh = 84 * S, by = float(r_.height()) - 240 * S - bh, cx = float(r_.width()) / 2;
		bool put = mode_ == kPlace || mode_ == kAimWall;
		const float all = put ? bw * 3 + 32 * S : bw;
		solid_.push_back({ cx - all / 2, by, all, bh });
		if (put) button({ cx - bw / 2, by, bw, bh }, bTurn, mode_ == kAimWall ? tr("Trocar peça", "Next piece", "Cambiar pieza") : tr("Girar", "Turn", "Girar"), mode_ == kPlace && turned_);
		if (put) button({ cx - all / 2, by, bw, bh }, bConfirm, mode_ == kAimWall && wallFrom_ < 0 ? tr("Começar", "Start", "Empezar") : tr("Construir", "Build", "Construir"), true);
		button({ cx + all / 2 - bw, by, bw, bh }, bCancel, tr("Cancelar", "Cancel", "Cancelar"));
	}
}

// ---------------------------------------------------------------- mensagens e explicações

void Game::drawMessages(double dt)
{
	const float size = (s_.touch ? 27 : 23) * S;
	float x = s_.touch ? float(s_.inset) + 125 * S : 20 * S, y = (s_.touch ? 88 : 70) * S;
	for (size_t i = 0; i < messages_.size(); i++) {
		Message &m = messages_[i];
		m.age += dt;
		float k = m.age > 6 ? std::max(0.f, float(7 - m.age)) : 1;
		if (m.x >= 0 && k > 0) {
			Button b;
			b.r = { x, y, t_.width(Font::Bold, size, m.text), size * 1.3f }, b.id = bKeep, b.arg = int(i);
			buttons_.push_back(b);
		}
		t_.draw(Font::Bold, size, x, y, m.text, m.color.fade(k));
		y += size * 1.35f;
	}
	std::erase_if(messages_, [](const Message &m) { return m.age > 7; });
	const float W = float(r_.width()), H = float(r_.height());
	auto banner = [&](const std::string &s) {
		float z = 30 * S, w = t_.width(Font::Bold, z, s) + 40 * S;
		r_.rect(W / 2 - w / 2, 76 * S, w, z * 1.7f, rgb(0x000000, 160));
		t_.draw(Font::Bold, z, W / 2, 76 * S + z * 0.24f, s, kAmber, Align::Center);
	};
	if (paused_ && panel_ == kNoPanel) banner(tr("Jogo pausado", "Game paused", "Juego en pausa"));
	else if (loopPick_ && cmdBox_.w > 0) banner(tr("Escolha a tropa que se repete", "Pick the troop to repeat", "Elige la tropa que se repite"));
	else if (mode_ != kNormal) {
		const char *s = mode_ == kPlace && !s_.touch ? tr("Escolha onde construir (R gira)", "Choose where to build (R turns it)", "Elige dónde construir (R gira)")
			: mode_ == kPlace ? tr("Escolha onde construir", "Choose where to build", "Elige dónde construir")
			: mode_ == kAimWall ? (wallFrom_ < 0 ? tr("Escolha o começo do muro", "Choose where the wall starts", "Elige el inicio del muro") : tr("Escolha o fim do muro", "Choose where the wall ends", "Elige el final del muro"))
			: mode_ == kAimSpawn ? tr("Escolha onde criar as tropas", "Choose where to create the troops", "Elige dónde crear las tropas")
			: mode_ == kAimGuard ? tr("Escolha a tropa ou o prédio a guardar", "Choose the troop or building to guard", "Elige la tropa o el edificio a proteger")
			: tr("Escolha o alvo", "Choose a target", "Elige el objetivo");
		banner(s);
	}
	const Player &p = world.players[size_t(me)];
	if (p.heroBack && !world.get(p.hero) && !p.defeated && panel_ == kNoPanel && !s_.touch)
		t_.draw(Font::Body, 21 * S, W / 2, H - 230 * S, fmt(tr("Seu herói volta em %d s", "Your hero returns in %d s", "Tu héroe vuelve en %d s"), std::max(0, p.heroBack - world.now) / kTicksPerSecond), kPale, Align::Center);
}

void Game::drawTooltip()
{
	Button b;
	if (s_.touch) {
		if (real_ > tipUntil_) return;
		b = tip_;
	} else {
		for (size_t i = buttons_.size(); i-- > 0;)
			if (buttons_[i].r.has(mx_, my_)) {
				b = buttons_[i];
				break;
			}
	}
	if (b.tipTitle.empty()) return;
	const float big = (s_.touch ? 29 : 24) * S, mid = (s_.touch ? 24 : 20) * S, W = float(r_.width()), H = float(r_.height());
	float width = (s_.touch ? 560 : 430) * S;
	std::vector<std::pair<std::string, Color>> lines;
	for (const std::string &part : split(b.tipText, "\n")) {
		bool bad = part[0] == '!';
		for (std::string &l : t_.wrap(Font::Body, mid, bad ? part.substr(1) : part, width)) lines.emplace_back(l, bad ? kBad : kPale);
	}
	Cost cost {};
	bool paid = b.code && (b.id == bProduce || b.id == bBuildItem);
	if (paid) cost = rules_.costOf(world.players[size_t(me)].race, b.code);
	float w = t_.width(Font::Title, big, b.tipTitle);
	for (auto &l : lines) w = std::max(w, t_.width(Font::Body, mid, l.first));
	if (paid) w = std::max(w, 330 * S);
	w += 28 * S;
	float h = big * 1.4f + float(lines.size()) * mid * 1.25f + (paid ? mid * 1.9f : 0) + 18 * S;
	float x = std::clamp(b.r.x + b.r.w / 2 - w / 2, 8 * S, std::max(8 * S, W - w - 8 * S)), y = b.r.y - h - 12 * S;
	if (y < 8 * S) y = std::min(H - h - 8 * S, b.r.y + b.r.h + 12 * S);
	frameBox({ x, y, w, h }, true);
	x += 14 * S, y += 8 * S;
	t_.draw(Font::Title, big, x, y, b.tipTitle, kAmber);
	y += big * 1.4f;
	if (paid) costLine(x, y + mid * 0.2f, mid, cost, true), y += mid * 1.9f;
	for (auto &l : lines) t_.draw(Font::Body, mid, x, y, l.first, l.second), y += mid * 1.25f;
}

void Game::drawHud(double dt)
{
	drawWeather(dt);
	if (panel_ == kScene) { // a conversa ocupa a tela
		drawPanels();
		return;
	}
	drawCommands();
	drawSelection();
	drawMinimap();
	drawBelt();
	drawTop();
	drawClock();
	drawTouchKeys();
	drawLesson();
	if (dragging_ || gesture_ == gBox) {
		float x0 = gesture_ == gBox && !fingers_.empty() ? fingers_[0].x0 : downX_, y0 = gesture_ == gBox && !fingers_.empty() ? fingers_[0].y0 : downY_;
		float x = std::min(x0, mx_), y = std::min(y0, my_), w = std::fabs(mx_ - x0), h = std::fabs(my_ - y0), e = std::max(1.f, 1.5f * S);
		r_.rect(x, y, w, h, rgb(0x60FF70, 28));
		Color c = rgb(0x8CFF90, 230);
		r_.rect(x, y, w, e, c), r_.rect(x, y + h, w, e, c), r_.rect(x, y, e, h, c), r_.rect(x + w, y, e, h, c);
	}
	drawMessages(dt);
	drawPanels();
	drawTooltip();
}
