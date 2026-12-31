// As janelas do editor de mapas: nome, lados, acontecimentos, conferência e ajuda.
#include "game/editor.h"
#include "game/ids.h"

#include <SDL.h>
#include <cmath>

using namespace trig;

namespace {
constexpr Color kAmber = rgb(0xD9B45B), kPale = rgb(0xF0E4C8), kDim = rgb(0xB0A286), kBad = rgb(0xFF7A5A), kWarn = rgb(0xFFC060);
constexpr int kMostEvents = 126, kRows = 8;

struct Named {
	int id;
	const char *name, *about;
};
/// O que faz o acontecimento disparar.
std::vector<Named> conditions()
{
	return {
		{ cTime, tr("O tempo passa", "Time passes", "Pasa el tiempo"), tr("Tantos segundos depois do começo, e de novo a cada tantos.", "So many seconds after the start, and again every so many.", "Tantos segundos tras el comienzo, y otra vez cada tantos.") },
		{ cUnitAt, tr("Tropas chegam a um lugar", "Troops reach a place", "Tropas llegan a un lugar"), tr("O lado tem tantas tropas dentro do círculo.", "The side has so many troops inside the circle.", "El bando tiene tantas tropas dentro del círculo.") },
		{ cHeroAt, tr("O herói chega a um lugar", "The hero reaches a place", "El héroe llega a un lugar"), tr("O herói do lado entra no círculo.", "The side's hero enters the circle.", "El héroe del bando entra en el círculo.") },
		{ cBuild, tr("Constroem", "They build", "Construyen"), tr("O lado termina tantas construções.", "The side finishes so many buildings.", "El bando termina tantas construcciones.") },
		{ cMake, tr("Treinam tropas", "They train troops", "Entrenan tropas"), tr("O lado treina tantas tropas.", "The side trains so many troops.", "El bando entrena tantas tropas.") },
		{ cKillUnit, tr("Matam tropas de um tipo", "They kill troops of a kind", "Matan tropas de un tipo"), tr("O lado mata tantas tropas daquele tipo.", "The side kills so many troops of that kind.", "El bando mata tantas tropas de ese tipo.") },
		{ cKillUnitOf, tr("Matam tropas de um lado", "They kill a side's troops", "Matan tropas de un bando"), tr("O lado mata tantas tropas do outro.", "The side kills so many of the other's troops.", "El bando mata tantas tropas del otro.") },
		{ cRaze, tr("Destroem construções de um tipo", "They raze buildings of a kind", "Destruyen construcciones de un tipo"), tr("O lado destrói tantas construções daquele tipo.", "The side razes so many buildings of that kind.", "El bando destruye tantas construcciones de ese tipo.") },
		{ cRazeOf, tr("Destroem construções de um lado", "They raze a side's buildings", "Destruyen construcciones de un bando"), tr("O lado destrói tantas construções do outro.", "The side razes so many of the other's buildings.", "El bando destruye tantas construcciones del otro.") },
		{ cConverted, tr("Convertem construções", "They convert buildings", "Convierten construcciones"), tr("O lado toma tantas construções convertendo.", "The side takes so many buildings by converting.", "El bando toma tantas construcciones convirtiendo.") },
		{ cSideOut, tr("Um lado é derrotado", "A side is defeated", "Un bando es derrotado"), tr("O lado escolhido sai da partida.", "The chosen side is out of the match.", "El bando elegido queda fuera de la partida.") },
		{ cHeroDead, tr("O herói cai", "The hero falls", "El héroe cae"), tr("O herói do lado morre pela primeira vez.", "The side's hero dies for the first time.", "El héroe del bando muere por primera vez.") },
		{ cCounter, tr("O contador chega a um número", "The counter reaches a number", "El contador llega a un número"), tr("O contador da partida, que outros acontecimentos somam.", "The match's counter, which other events add to.", "El contador de la partida, que otros acontecimientos suman.") },
	};
}
constexpr int kNothing = -1;
/// O que acontece.
std::vector<Named> effects()
{
	return {
		{ kNothing, tr("Nada", "Nothing", "Nada"), "" },
		{ eScene, tr("Mostrar uma mensagem", "Show a message", "Mostrar un mensaje"), tr("\"Nome: texto\" põe um nome em cima; | separa as páginas.", "\"Name: text\" puts a name on top; | separates pages.", "\"Nombre: texto\" pone un nombre arriba; | separa las páginas.") },
		{ eUnits, tr("Dar tropas", "Give troops", "Dar tropas"), tr("As tropas aparecem no lugar escolhido.", "The troops appear at the chosen place.", "Las tropas aparecen en el lugar elegido.") },
		{ eNamed, tr("Dar uma tropa com nome", "Give a named troop", "Dar una tropa con nombre"), tr("Uma só, com o nome que você escrever.", "Just one, with the name you write.", "Una sola, con el nombre que escribas.") },
		{ eWin, tr("Vencer a partida", "Win the match", "Ganar la partida"), "" },
		{ eLose, tr("Perder a partida", "Lose the match", "Perder la partida"), "" },
		{ eFlag, tr("Ligar uma marca", "Set a mark", "Activar una marca"), tr("Outros acontecimentos podem esperar por ela.", "Other events can wait for it.", "Otros acontecimientos pueden esperarla.") },
		{ eReveal, tr("Mostrar uma parte do mapa", "Reveal part of the map", "Mostrar una parte del mapa"), "" },
		{ eBlast, tr("Explosão", "Explosion", "Explosión"), tr("Só para ver; para ferir, some o efeito de ferir.", "For show; to hurt, add the damage effect.", "Solo para ver; para herir, suma el efecto de herir.") },
		{ eDamage, tr("Ferir quem está perto", "Hurt whoever is near", "Herir a quien está cerca"), "" },
		{ eSound, tr("Tocar um som", "Play a sound", "Tocar un sonido"), "" },
		{ eRain, tr("Chuva", "Rain", "Lluvia"), "" },
		{ eDay, tr("Noite ou dia", "Night or day", "Noche o día"), "" },
		{ eClock, tr("Relógio de contagem", "Countdown clock", "Reloj de cuenta atrás"), tr("Quando zera, liga a marca.", "When it runs out, it sets the mark.", "Cuando llega a cero, activa la marca.") },
		{ eCounterOn, tr("Mostrar o contador", "Show the counter", "Mostrar el contador"), "" },
		{ eCounterSet, tr("Pôr um número no contador", "Set the counter", "Poner un número en el contador"), "" },
		{ eCounterAdd, tr("Somar ao contador", "Add to the counter", "Sumar al contador"), "" },
	};
}
std::string nameIn(const std::vector<Named> &all, int id)
{
	for (const Named &n : all)
		if (n.id == id) return n.name;
	return fmt(tr("Do jogo original (%d)", "From the original game (%d)", "Del juego original (%d)"), id);
}
std::string aboutIn(const std::vector<Named> &all, int id)
{
	for (const Named &n : all)
		if (n.id == id) return n.about;
	return "";
}
struct Noise {
	const char *file, *pt, *en, *es;
};
constexpr Noise kNoises[] = { { "Lightning.wav", "Trovão", "Thunder", "Trueno" }, { "HeroLevelUp.wav", "Fanfarra", "Fanfare", "Fanfarria" }, { "Victory.wav", "Vitória", "Victory", "Victoria" }, { "battle.wav", "Batalha", "Battle", "Batalla" }, { "ambush.wav", "Emboscada", "Ambush", "Emboscada" },
	{ "Scream.wav", "Grito", "Scream", "Grito" }, { "Skeleton.wav", "Ossos", "Bones", "Huesos" }, { "Boom.wav", "Explosão", "Explosion", "Explosión" }, { "Magic.wav", "Magia", "Magic", "Magia" }, { "Stomp.wav", "Pisada", "Stomp", "Pisotón" }, { "merchant.wav", "Mercador", "Merchant", "Mercader" } };
int noiseOf(const std::string &file)
{
	for (size_t i = 0; i < std::size(kNoises); i++)
		if (lower(file) == lower(kNoises[i].file)) return int(i);
	return -1;
}
const char *moneyName(int m)
{
	const char *const names[] = { tr("Muito poucos (100)", "Very few (100)", "Muy pocos (100)"), tr("Poucos (250)", "Few (250)", "Pocos (250)"), tr("Médios (500)", "Average (500)", "Medios (500)"), tr("Muitos (1000)", "Many (1000)", "Muchos (1000)"), tr("Fartura (2000)", "Plenty (2000)", "Abundancia (2000)") };
	return names[std::clamp(m, 0, 4)];
}
const char *mindName(int ai)
{
	const char *const names[] = { tr("Fica parado", "Stands still", "Se queda quieto"), tr("Escudeiro", "Squire", "Escudero"), tr("Cavaleiro", "Knight", "Caballero"), tr("Lorde", "Lord", "Señor"), tr("Príncipe", "Prince", "Príncipe"), tr("Senhor da Guerra", "Warlord", "Señor de la Guerra"), tr("Imperador", "Emperor", "Emperador"), tr("Só marcha e ataca", "Only marches and attacks", "Solo marcha y ataca") };
	return names[std::clamp(ai, 0, 7)];
}
const char *whoName(int who)
{
	const char *const names[] = { tr("Todos", "Everyone", "Todos"), tr("Quem disparou", "Whoever triggered it", "Quien lo activó"), tr("Os outros", "The others", "Los otros"), tr("Um lado", "One side", "Un bando"), tr("Todos menos um lado", "Everyone but one side", "Todos menos un bando") };
	return names[std::clamp(who, 0, 4)];
}
bool hasCode(int cond) { return cond == cUnitAt || cond == cBuild || cond == cMake || cond == cKillUnit || cond == cRaze || cond == cConverted; }
bool codeIsHouse(int cond) { return cond == cBuild || cond == cRaze || cond == cConverted; }
} // namespace

std::string Editor::codeName(Code c) const
{
	if (!c) return tr("Qualquer", "Any", "Cualquiera");
	const std::string s = rules_.nameOf(c);
	return s.empty() ? c.str() : s;
}

// ---------------------------------------------------------------- campos

int Editor::fieldValue(int slot) const
{
	if (event_ < 0 || size_t(event_) >= map_.triggers.size()) return 0;
	const MapTrigger &t = map_.triggers[size_t(event_)];
	if (slot >= efEffect) {
		const MapEffect &e = t.effects[size_t(slot / efEffect - 1) & 3];
		switch (slot % efEffect) {
		case efType: return e.on ? e.type : kNothing;
		case efWho: return e.who;
		case efSide: return e.side < 0 || e.side > kNoSide ? kNoSide : e.side;
		case efP1: return e.p1;
		case efP2: return e.p2;
		case efP3: return e.p3;
		case efCode: return i32(e.code.v);
		case efPlace: return e.y * 1024 + e.x;
		default: return 0;
		}
	}
	switch (slot) {
	case fiSide: return t.side < 0 || t.side > kNoSide ? kNoSide : t.side;
	case fiCond: return t.cond;
	case fiAmount: return t.amount;
	case fiOther: return t.arg < 0 || t.arg > kNoSide ? kNoSide : t.arg;
	case fiCode: return t.arg == -1 ? 0 : i32(t.code.v);
	case fiRadius: return t.radius;
	case fiEvery: return t.every;
	case fiRepeat: return t.repeat;
	case fiPlace: return t.y * 1024 + t.x;
	default: return 0;
	}
}

void Editor::setField(int slot, int v)
{
	if (event_ < 0 || size_t(event_) >= map_.triggers.size()) return;
	begin();
	MapTrigger &t = map_.triggers[size_t(event_)];
	moved_ = true;
	if (slot >= efEffect) {
		MapEffect &e = t.effects[size_t(slot / efEffect - 1) & 3];
		const int cx = map_.starts.empty() ? map_.w / 2 : map_.starts[0].cx, cy = map_.starts.empty() ? map_.h / 2 : map_.starts[0].cy;
		switch (slot % efEffect) {
		case efType: { // outro tipo: os campos voltam ao que faz sentido nele
			e = {};
			if (v == kNothing) break;
			e.on = true, e.type = i16(v), e.who = v == eWin || v == eLose || v == eUnits || v == eNamed ? 3 : 0, e.x = i16(cx), e.y = i16(cy);
			e.p1 = v == eUnits ? 5 : v == eDamage ? 50 : v == eReveal ? 12 : v == eRain || v == eCounterOn || v == eCounterAdd ? 1 : 0;
			e.p2 = v == eDamage ? 6 : v == eClock ? 5 : 0;
			if (v == eUnits || v == eNamed) { // para começar, a primeira tropa de luta da raça do lado
				for (int u : rules_.troopsOf(map_.starts.empty() ? 0 : map_.starts[0].race))
					if (const UnitDef &d = rules_.units[size_t(u)]; !e.code && World::enlists(d) && !(d.abilities & kBuilder)) e.code = d.code;
				if (!e.code && !rules_.units.empty()) e.code = rules_.units[0].code;
				e.p3 = i32(e.code.v);
			}
			if (v == eSound) e.text = kNoises[0].file;
			break;
		}
		case efWho: e.who = i16(std::clamp(v, 0, 4)); break;
		case efSide: e.side = i16(std::clamp(v, 0, kNoSide)); break;
		case efP1: {
			const bool mark = e.type == eFlag || e.type == eClock, sum = e.type == eCounterAdd || e.type == eCounterSet;
			const int most = mark ? 15 : e.type == eUnits ? 40 : e.type == eRain ? 2 : e.type == eCounterOn ? 1 : e.type == eReveal ? 60 : e.type == eScene ? 100 : 9999;
			e.p1 = i16(std::clamp(v, sum ? -9999 : 0, most));
			break;
		}
		case efP2: e.p2 = i16(std::clamp(v, 1, e.type == eClock ? 120 : 40)); break;
		case efP3: e.p3 = std::clamp(v, 0, e.type == eBlast ? 2 : e.type == eDay ? 1 : 6); break;
		case efCode: e.code.v = u32(v), e.p3 = v; break;
		case efPlace: e.x = i16(v % 1024), e.y = i16(v / 1024); break;
		default: break;
		}
	} else
		switch (slot) {
		case fiSide: t.side = i16(std::clamp(v, 0, kNoSide)); break;
		case fiCond:
			t.cond = i16(v), t.arg = v == cKillUnitOf || v == cRazeOf || v == cSideOut ? std::min(1, sideCount() - 1) : -1;
			t.code = {}, t.amount = v == cCounter ? 10 : 1;
			if (v == cTime) t.every = 60;
			if (v == cUnitAt || v == cHeroAt) {
				if (!t.radius) t.radius = 5;
				if (!t.x && !t.y) t.x = i16(map_.w / 2), t.y = i16(map_.h / 2);
			}
			break;
		case fiAmount: t.amount = i16(std::clamp(v, t.cond == cCounter ? -9999 : 1, 9999)); break;
		case fiOther: t.arg = std::clamp(v, 0, t.cond == cSideOut ? std::max(0, sideCount() - 1) : kNoSide); break;
		case fiCode: t.code.v = u32(v), t.arg = v ? v : -1; break;
		case fiRadius: t.radius = i16(std::clamp(v, 1, 60)); break;
		case fiEvery: t.every = u16(std::clamp(v, 1, 7200)); break;
		case fiRepeat: t.repeat = u16(std::clamp(v, 0, 999)); break;
		case fiPlace: t.x = i16(v % 1024), t.y = i16(v / 1024); break;
		default: break;
		}
	finish();
}

/// Um passo para cima ou para baixo; os números grandes andam mais depressa, e as listas dão a volta.
void Editor::step(int slot, int by)
{
	const int v = fieldValue(slot), kind = slot >= efEffect ? slot % efEffect : 0;
	const int type = slot >= efEffect ? fieldValue(slot - kind + efType) : 0;
	const auto wrap = [&](int n) { setField(slot, (v + by + n) % n); };
	const auto sides = [&](bool any) { // os lados do mapa e, depois deles, "qualquer"
		const int n = sideCount() + any, at = v >= sideCount() ? sideCount() : v, to = (at + by + n) % n;
		setField(slot, to >= sideCount() ? kNoSide : to);
	};
	if (slot == fiSide) return sides(true);
	if (slot == fiOther) return sides(fieldValue(fiCond) != cSideOut);
	if (kind == efSide) return sides(type == eUnits || type == eNamed || type == eDamage);
	if (kind == efWho) return wrap(5);
	if (kind == efP3) return wrap(type == eBlast ? 3 : type == eDay ? 2 : 7);
	if (kind == efP1 && (type == eRain || type == eCounterOn)) return wrap(type == eRain ? 3 : 2);
	if (kind == efText) { // os sons
		const int n = int(std::size(kNoises)), at = std::max(0, noiseOf(map_.triggers[size_t(event_)].effects[size_t(slot / efEffect - 1)].text));
		begin();
		map_.triggers[size_t(event_)].effects[size_t(slot / efEffect - 1)].text = kNoises[size_t((at + by + n) % n)].file;
		moved_ = true;
		finish();
		a_.play(kNoises[size_t((at + by + n) % n)].file, 0.8f);
		return;
	}
	const bool wide = slot == fiEvery || (slot == fiAmount && fieldValue(fiCond) == cCounter) || (kind == efP1 && type != eFlag && type != eClock && type != eScene && type != eUnits && type != eReveal);
	const int size = std::abs(by > 0 ? v : v - 1), unit = !wide || size < 10 ? 1 : size < 60 ? 5 : size < 600 ? 30 : 300;
	int to = v + by * unit;
	if (unit > 1) to = by > 0 ? to / unit * unit : (to + unit - 1) / unit * unit;
	setField(slot, to);
}

void Editor::field(Rect r, const std::string &label, int slot, const std::string &shown, bool wide)
{
	const float z = std::min(r.h * 0.5f, 25 * S), box = r.w * (wide ? 0.66f : 0.52f), x = r.x + r.w - box, b = r.h * 1.05f;
	t_.draw(Font::Body, z, r.x, r.y + (r.h - z * 1.2f) / 2, t_.fit(Font::Body, z, label, r.w - box - 10 * S), kPale);
	button({ x, r.y, b, r.h }, edLess, "<", false, true, slot), button({ x + box - b, r.y, b, r.h }, edMore, ">", false, true, slot);
	r_.rect(x + b + 4 * S, r.y, box - b * 2 - 8 * S, r.h, rgb(0x0A0806, 200));
	float q = z;
	const float room = box - b * 2 - 20 * S;
	if (const float w = t_.width(Font::Bold, q, shown); w > room) q *= std::max(0.7f, room / w);
	t_.draw(Font::Bold, q, x + box / 2, r.y + (r.h - q * 1.2f) / 2, t_.fit(Font::Bold, q, shown, room), kAmber, Align::Center);
}

/// Em palavras, para a lista: o que dispara e o que acontece.
std::string Editor::summary(const MapTrigger &t) const
{
	const std::string who = sideName(t.side, true), code = t.arg == -1 || !t.code ? "" : codeName(t.code);
	const int n = std::max<int>(1, t.amount);
	const auto count = [&](const char *what) { return code.empty() ? fmt("%d %s", n, what) : fmt("%d × %s", n, code.c_str()); };
	const char *const troops = tr("tropas", "troops", "tropas"), *const houses = tr("construções", "buildings", "construcciones");
	std::string s;
	switch (t.cond) {
	case cTime: s = fmt(t.repeat == 1 ? tr("Aos %d s", "At %d s", "A los %d s") : tr("A cada %d s", "Every %d s", "Cada %d s"), t.every); break;
	case cUnitAt: s = fmt(tr("%s leva %s a %d, %d", "%s brings %s to %d, %d", "%s lleva %s a %d, %d"), who.c_str(), count(troops).c_str(), t.x, t.y); break;
	case cHeroAt: s = fmt(tr("O herói de %s chega a %d, %d", "The hero of %s reaches %d, %d", "El héroe de %s llega a %d, %d"), who.c_str(), t.x, t.y); break;
	case cBuild: s = fmt(tr("%s constrói %s", "%s builds %s", "%s construye %s"), who.c_str(), count(houses).c_str()); break;
	case cMake: s = fmt(tr("%s treina %s", "%s trains %s", "%s entrena %s"), who.c_str(), count(troops).c_str()); break;
	case cKillUnit: s = fmt(tr("%s mata %s", "%s kills %s", "%s mata %s"), who.c_str(), count(troops).c_str()); break;
	case cKillUnitOf: s = fmt(tr("%s mata %d tropas de %s", "%s kills %d troops of %s", "%s mata %d tropas de %s"), who.c_str(), n, sideName(t.arg, true).c_str()); break;
	case cRaze: s = fmt(tr("%s destrói %s", "%s razes %s", "%s destruye %s"), who.c_str(), count(houses).c_str()); break;
	case cRazeOf: s = fmt(tr("%s destrói %d construções de %s", "%s razes %d buildings of %s", "%s destruye %d construcciones de %s"), who.c_str(), n, sideName(t.arg, true).c_str()); break;
	case cConverted: s = fmt(tr("%s converte %s", "%s converts %s", "%s convierte %s"), who.c_str(), count(houses).c_str()); break;
	case cSideOut: s = fmt(tr("%s é derrotado", "%s is defeated", "%s es derrotado"), sideName(t.arg, true).c_str()); break;
	case cHeroDead: s = fmt(tr("O herói de %s cai", "The hero of %s falls", "El héroe de %s cae"), who.c_str()); break;
	case cCounter: s = fmt(tr("O contador chega a %d", "The counter reaches %d", "El contador llega a %d"), t.amount); break;
	default: s = nameIn({}, t.cond); break;
	}
	return s;
}

// ---------------------------------------------------------------- janelas

void Editor::drawPanes()
{
	if (panel_ == eNone) return;
	const float W = float(r_.width()), H = float(r_.height());
	struct Size {
		float w, h;
		const char *title;
	} z {};
	switch (panel_) {
	case eMenu: z = { 620, 790, tr("Editor de mapas", "Map editor", "Editor de mapas") }; break;
	case eProps: z = { 1000, 520, tr("O mapa", "The map", "El mapa") }; break;
	case eSides: z = { 1640, 800, tr("Lados", "Sides", "Bandos") }; break;
	case eEvents: z = { 1500, 860, tr("Acontecimentos", "Events", "Acontecimientos") }; break;
	case eEvent: z = { 1640, 900, "" }; break;
	case eCode: z = { 1400, 900, tr("Escolha", "Choose", "Elige") }; break;
	case eCheck: z = { 1240, 800, tr("Conferir o mapa", "Check the map", "Revisar el mapa") }; break;
	case eHelp: z = { 1300, 860, tr("Como usar", "How to use", "Cómo se usa") }; break;
	default: z = { 860, 420, tr("Sair do editor", "Leave the editor", "Salir del editor") }; break;
	}
	r_.rect(0, 0, W, H, rgb(0x000000, 130));
	solid_.push_back({ 0, 0, W, H });
	buttons_.clear();
	const float keep = S;
	S = std::min({ keep * (s_.touch ? 1.32f : 1.f), H * 0.97f / z.h, (W - float(s_.inset) * 2) * 0.97f / z.w });
	const Rect r { std::floor((W - z.w * S) / 2), std::floor((H - z.h * S) / 2), z.w * S, z.h * S };
	frameBox(r, true);
	const std::string title = panel_ == eEvent ? fmt(tr("Acontecimento %d", "Event %d", "Acontecimiento %d"), event_ + 1) : std::string(z.title);
	t_.draw(Font::Title, 40 * S, r.x + r.w / 2, r.y + 16 * S, title, kAmber, Align::Center);
	r_.gradient(r.x + 30 * S, r.y + 74 * S, r.w - 60 * S, 2 * S, rgb(0x7D6538), rgb(0x7D6538));
	button({ r.x + r.w - 62 * S, r.y + 14 * S, 48 * S, 48 * S }, edClose, "X");
	const Rect in { r.x + 30 * S, r.y + 90 * S, r.w - 60 * S, r.h - 112 * S };
	switch (panel_) {
	case eMenu: paneMenu(in); break;
	case eProps: paneProps(in); break;
	case eSides: paneSides(in); break;
	case eEvents: paneEvents(in); break;
	case eEvent: paneEvent(in); break;
	case eCode: paneCode(in); break;
	case eCheck: paneCheck(in); break;
	case eHelp: paneHelp(in); break;
	default: paneLeave(in); break;
	}
	S = keep;
	if (typing_ && s_.touch) { // o teclado do celular cobre a janela: o que se escreve aparece em cima
		const float size = 32 * S * 1.2f, h = size * 2.1f;
		r_.rect(0, 0, W, h, rgb(0x0A0806, 245)), r_.rect(0, h, W, 2 * S, kAmber);
		const std::string *s = typed();
		std::string shown = s ? *s : "";
		const float room = W - 300 * S;
		while (t_.width(Font::Body, size, shown) > room && !shown.empty()) shown.erase(0, 1); // o fim é o que importa
		while (!shown.empty() && (u8(shown[0]) & 0xC0) == 0x80) shown.erase(0, 1);
		t_.draw(Font::Body, size, float(s_.inset) + 24 * S, size * 0.45f, shown + (int(real_ * 2) % 2 ? "|" : " "), kPale);
		button({ W - float(s_.inset) - 190 * S, h * 0.14f, 170 * S, h * 0.72f }, edTyped, tr("Pronto", "Done", "Listo"), true);
	}
}

void Editor::paneMenu(Rect r)
{
	const std::pair<std::string, int> all[] = {
		{ tr("Voltar ao mapa", "Back to the map", "Volver al mapa"), eNone }, { tr("Nome do mapa", "Map name", "Nombre del mapa"), eProps }, { tr("Lados", "Sides", "Bandos"), eSides },
		{ fmt(tr("Acontecimentos (%d)", "Events (%d)", "Acontecimientos (%d)"), int(map_.triggers.size())), eEvents }, { tr("Conferir o mapa", "Check the map", "Revisar el mapa"), eCheck }, { tr("Como usar", "How to use", "Cómo se usa"), eHelp },
	};
	const float g = 12 * S, h = (r.h - g * 9) / 9;
	float y = r.y + g;
	for (const auto &[name, to] : all) button({ r.x, y, r.w, h }, edPane, name, false, true, to), y += h + g;
	y += g;
	const float w = (r.w - g) / 2;
	button({ r.x, y, w, h }, edTest, tr("Testar", "Test", "Probar")), button({ r.x + w + g, y, w, h }, edSave, tr("Gravar", "Save", "Guardar"), dirty_);
	y += h + g;
	button({ r.x, y, r.w, h }, edPane, tr("Sair do editor", "Leave the editor", "Salir del editor"), false, true, eLeave);
}

void Editor::paneProps(Rect r)
{
	const float z = 27 * S;
	float y = r.y + 8 * S;
	t_.draw(Font::Body, z, r.x, y, tr("Nome, com até 31 letras", "Name, up to 31 letters", "Nombre, de hasta 31 letras"), kPale), y += z * 1.5f;
	const Rect f { r.x, y, r.w, 62 * S };
	button(f, edTitle, "", typing_ == fiTitle);
	t_.draw(Font::Bold, z, f.x + 18 * S, f.y + 14 * S, map_.name + (typing_ == fiTitle && int(real_ * 2) % 2 ? "|" : ""), kPale);
	y += f.h + 26 * S;
	const std::string lines[] = {
		fmt(tr("Tamanho: %d × %d células", "Size: %d × %d cells", "Tamaño: %d × %d celdas"), map_.w, map_.h),
		fmt(tr("%d enfeites, %d construções, %d tropas, %d baús", "%d decorations, %d buildings, %d troops, %d chests", "%d adornos, %d construcciones, %d tropas, %d cofres"), int(map_.features.size()), int(map_.buildings.size()), int(map_.armies.size()), int(map_.chests.size())),
		fmt(tr("Arquivo: %s, na pasta de mapas do Etheria", "File: %s, in Etheria's maps folder", "Archivo: %s, en la carpeta de mapas de Etheria"), order_.file.substr(1).c_str()),
	};
	for (const std::string &s : lines) t_.draw(Font::Body, z, r.x, y, t_.fit(Font::Body, z, s, r.w), kDim), y += z * 1.55f;
	const float w = 260 * S;
	button({ r.x + r.w - w, r.y + r.h - 60 * S, w, 56 * S }, edPane, tr("Pronto", "Done", "Listo"), true, true, eMenu);
}

void Editor::paneSides(Rect r)
{
	const float z = 23 * S, h = 62 * S, g = 12 * S;
	const char *const heads[] = { tr("Lado", "Side", "Bando"), tr("Raça", "Race", "Raza"), tr("Time", "Team", "Equipo"), tr("Recursos no começo", "Starting resources", "Recursos al comienzo"), tr("Como joga", "How it plays", "Cómo juega"), tr("Herói", "Hero", "Héroe") };
	const float unit = r.w / 1580;
	float y = r.y;
	const float at[] = { 0, 130, 470, 660, 1010, 1420 };
	for (int i = 0; i < 6; i++) t_.draw(Font::Bold, z, r.x + at[i] * unit, y, heads[i], kAmber);
	y += z * 1.7f;
	const auto pick = [&](int side, int what, float x, float w, const std::string &shown) {
		const float b = h * 0.8f;
		button({ x, y, b, h }, edShift, "<", false, true, side * 16 + what * 2), button({ x + w - b, y, b, h }, edShift, ">", false, true, side * 16 + what * 2 + 1);
		r_.rect(x + b + 3 * S, y, w - b * 2 - 6 * S, h, rgb(0x0A0806, 200));
		float q = z;
		const float room = w - b * 2 - 16 * S;
		if (const float tw = t_.width(Font::Bold, q, shown); tw > room) q *= std::max(0.66f, room / tw);
		t_.draw(Font::Bold, q, x + w / 2, y + (h - q * 1.2f) / 2, t_.fit(Font::Bold, q, shown, room), kPale, Align::Center);
	};
	for (int i = 0; i < sideCount(); i++) {
		const MapStart &s = map_.starts[size_t(i)];
		r_.rect(r.x, y + 8 * S, 26 * S, h - 16 * S, rgb(kTeamRgb[i]));
		t_.draw(Font::Bold, z * 1.2f, r.x + 44 * S, y + (h - z * 1.44f) / 2, std::to_string(i + 1), kPale);
		pick(i, 0, r.x + at[1] * unit, 325 * unit, raceTitle(races()[size_t(s.race)].letter, races()[size_t(s.race)].name));
		pick(i, 1, r.x + at[2] * unit, 175 * unit, std::to_string(s.team + 1));
		pick(i, 2, r.x + at[3] * unit, 335 * unit, moneyName(s.resources));
		pick(i, 3, r.x + at[4] * unit, 395 * unit, mindName(s.ai));
		button({ r.x + at[5] * unit, y, 160 * unit, h }, edShift, s.noHero ? tr("Sem herói", "No hero", "Sin héroe") : tr("Com herói", "Has a hero", "Con héroe"), !s.noHero, true, i * 16 + 8);
		y += h + g;
	}
	const float by = r.y + r.h - 60 * S;
	button({ r.x, by, 260 * S, 56 * S }, edSides, tr("Mais um lado", "Add a side", "Añadir bando"), false, sideCount() < 6, 1);
	button({ r.x + 276 * S, by, 260 * S, 56 * S }, edSides, tr("Tirar o último", "Remove the last", "Quitar el último"), false, sideCount() > 1, -1);
	button({ r.x + r.w - 260 * S, by, 260 * S, 56 * S }, edPane, tr("Pronto", "Done", "Listo"), true, true, eMenu);
	t_.draw(Font::Body, z * 0.95f, r.x, by - z * 2, t_.fit(Font::Body, z * 0.95f, tr("É assim que o mapa é jogado no Testar. Na tela Batalha e na sala em rede, quem joga pode trocar tudo isto.", "This is how the map plays under Test. On the Battle screen and in network rooms, the players can change all of it.", "Así se juega el mapa en Probar. En la pantalla Batalla y en la sala en red, quien juega puede cambiarlo todo."), r.w), kDim);
}

void Editor::paneEvents(Rect r)
{
	const float z = 24 * S, by = r.y + r.h - 60 * S;
	const int n = int(map_.triggers.size()), pages = std::max(1, (n + kRows - 1) / kRows);
	page_ = std::clamp(page_, 0, pages - 1);
	if (!n)
		for (float y = r.y + 20 * S; const std::string &l : t_.wrap(Font::Body, z * 1.1f, tr("Um acontecimento tem uma condição e até quatro efeitos: quando o herói chega à ponte, uma emboscada aparece; aos dez minutos, começa a chover; quando o último covil cai, a partida é vencida.", "An event has one condition and up to four effects: when the hero reaches the bridge, an ambush appears; at ten minutes, it starts raining; when the last lair falls, the match is won.", "Un acontecimiento tiene una condición y hasta cuatro efectos: cuando el héroe llega al puente, aparece una emboscada; a los diez minutos, empieza a llover; cuando cae la última guarida, se gana la partida."), r.w))
			t_.draw(Font::Body, z * 1.1f, r.x, y, l, kDim), y += z * 1.5f;
	const float h = (by - r.y - 16 * S) / float(kRows);
	const auto kinds = effects();
	for (int k = 0; k < kRows; k++) {
		const int i = page_ * kRows + k;
		if (i >= n) break;
		const MapTrigger &t = map_.triggers[size_t(i)];
		const Rect q { r.x, r.y + float(k) * h, r.w - 330 * S, h - 8 * S };
		button(q, edEvent, "", false, true, i);
		t_.draw(Font::Title, z, q.x + 16 * S, q.y + 8 * S, std::to_string(i + 1), kAmber);
		std::string what;
		for (const MapEffect &e : t.effects)
			if (e.on) what += (what.empty() ? "" : "; ") + (e.type == eScene && !e.text.empty() ? "\"" + e.text + "\"" : nameIn(kinds, e.type) + (e.type == eUnits || e.type == eNamed ? ": " + codeName(e.code) : ""));
		t_.draw(Font::Bold, z, q.x + 66 * S, q.y + 7 * S, t_.fit(Font::Bold, z, summary(t), q.w - 80 * S), kPale);
		t_.draw(Font::Body, z * 0.9f, q.x + 66 * S, q.y + 7 * S + z * 1.3f, t_.fit(Font::Body, z * 0.9f, what.empty() ? tr("não faz nada", "does nothing", "no hace nada") : what, q.w - 80 * S), what.empty() ? kWarn : kDim);
		button({ q.x + q.w + 8 * S, q.y, 150 * S, q.h }, edCopyEvent, tr("Copiar", "Copy", "Copiar"), false, n < kMostEvents, i);
		button({ q.x + q.w + 166 * S, q.y, 164 * S, q.h }, edDropEvent, tr("Apagar", "Delete", "Borrar"), false, true, i);
	}
	button({ r.x, by, 340 * S, 56 * S }, edNewEvent, tr("Novo acontecimento", "New event", "Nuevo acontecimiento"), false, n < kMostEvents);
	if (pages > 1) {
		button({ r.x + 360 * S, by, 80 * S, 56 * S }, edPage, "<", false, page_ > 0, -1), button({ r.x + 560 * S, by, 80 * S, 56 * S }, edPage, ">", false, page_ + 1 < pages, 1);
		t_.draw(Font::Body, z, r.x + 500 * S, by + 14 * S, fmt("%d / %d", page_ + 1, pages), kPale, Align::Center);
	}
	button({ r.x + r.w - 260 * S, by, 260 * S, 56 * S }, edPane, tr("Pronto", "Done", "Listo"), true, true, eMenu);
}

void Editor::paneEvent(Rect r)
{
	if (event_ < 0 || size_t(event_) >= map_.triggers.size()) {
		panel_ = eEvents;
		return;
	}
	const MapTrigger &t = map_.triggers[size_t(event_)];
	const float z = 25 * S, h = 54 * S, g = 9 * S, w = r.w * 0.47f;
	const auto choice = [&](float x, float &y, float cw, const std::string &label, int slot, const std::string &shown, bool face = false) {
		const float box = cw * (label.empty() ? 1.f : 0.66f);
		if (!label.empty()) t_.draw(Font::Body, z, x, y + (h - z * 1.2f) / 2, t_.fit(Font::Body, z, label, cw - box - 8 * S), kPale);
		button({ x + cw - box, y, box, h }, slot % efEffect == (slot >= efEffect ? int(efPlace) : int(fiPlace)) ? edPlace : edCode, shown, false, true, slot);
		if (face)
			if (const Code c { [&] { Code v; v.v = u32(fieldValue(slot)); return v; }() }; c) drawPicture(rules_.unit(c) >= 0 ? kArmy : kBuilding, c, { x + cw - box + 4 * S, y + 4 * S, h - 8 * S, h - 8 * S });
		y += h + g;
	};
	const auto spot = [&](int v) { return fmt(tr("%d, %d (escolher no mapa)", "%d, %d (pick on the map)", "%d, %d (elegir en el mapa)"), v % 1024, v / 1024); };
	const auto about = [&](float x, float &y, float cw, const std::string &s) {
		for (const std::string &l : t_.wrap(Font::Body, z * 0.86f, s, cw)) t_.draw(Font::Body, z * 0.86f, x, y, l, kDim), y += z * 1.08f;
		y += g;
	};
	// Quando
	float x = r.x, y = r.y;
	t_.draw(Font::Title, z * 1.15f, x, y, tr("Quando", "When", "Cuando"), kAmber), y += z * 1.7f;
	const auto conds = conditions();
	choice(x, y, w, "", fiCond, nameIn(conds, t.cond));
	about(x, y, w, aboutIn(conds, t.cond));
	const auto row = [&](const char *label, int slot, const std::string &shown) { field({ x, y, w, h }, label, slot, shown, true), y += h + g; };
	if (t.cond != cTime && t.cond != cSideOut && t.cond != cCounter) row(tr("Quem", "Who", "Quién"), fiSide, sideName(fieldValue(fiSide), true));
	if (t.cond == cKillUnitOf || t.cond == cRazeOf || t.cond == cSideOut) row(t.cond == cSideOut ? tr("Lado", "Side", "Bando") : tr("De quem", "Whose", "De quién"), fiOther, sideName(fieldValue(fiOther), true));
	if (t.cond == cTime) row(tr("Segundos", "Seconds", "Segundos"), fiEvery, t.every >= 60 ? fmt("%d (%d:%02d)", t.every, t.every / 60, t.every % 60) : std::to_string(t.every));
	else if (t.cond != cHeroAt && t.cond != cSideOut && t.cond != cHeroDead) row(t.cond == cCounter ? tr("Número", "Number", "Número") : tr("Quantos", "How many", "Cuántos"), fiAmount, std::to_string(t.amount));
	if (hasCode(t.cond)) choice(x, y, w, tr("Do tipo", "Of type", "Del tipo"), fiCode, codeName(t.arg == -1 ? Code() : t.code), true);
	if (t.cond == cUnitAt || t.cond == cHeroAt) choice(x, y, w, tr("Lugar", "Place", "Lugar"), fiPlace, spot(fieldValue(fiPlace))), row(tr("Raio em células", "Radius in cells", "Radio en celdas"), fiRadius, std::to_string(t.radius));
	row(tr("Quantas vezes", "How many times", "Cuántas veces"), fiRepeat, t.repeat ? std::to_string(t.repeat) : std::string(tr("Sempre", "Always", "Siempre")));
	t_.draw(Font::Body, z, x, y + 4 * S, t_.fit(Font::Body, z, tr("Só depois das marcas (de 1 a 16)", "Only after the marks (1 to 16)", "Solo después de las marcas (de 1 a 16)"), w), kPale), y += z * 1.5f;
	const float bw = (w - g * 7) / 8;
	for (int i = 0; i < 16; i++) button({ x + float(i % 8) * (bw + g), y + float(i / 8) * (h * 0.8f + g), bw, h * 0.8f }, edNeed, std::to_string(i + 1), (t.needs >> i & 1) != 0, true, i);

	// Acontece
	x = r.x + r.w - w, y = r.y;
	r_.rect(r.x + r.w / 2 - S, r.y, 2 * S, r.h - 70 * S, rgb(0x7D6538));
	t_.draw(Font::Title, z * 1.15f, x, y, tr("Acontece", "Then", "Sucede"), kAmber), y += z * 1.7f;
	page_ = std::clamp(page_, 0, 3);
	const auto kinds = effects();
	const float tw = (w - g * 3) / 4;
	for (int i = 0; i < 4; i++) {
		button({ x + float(i) * (tw + g), y, tw, h * 0.9f }, edPage, std::to_string(i + 1), page_ == i, true, 100 + i);
		if (t.effects[size_t(i)].on) r_.rect(x + float(i) * (tw + g) + 8 * S, y + h * 0.9f - 9 * S, tw - 16 * S, 4 * S, kAmber); // já tem um efeito
	}
	y += h * 0.9f + g * 1.5f;
	const MapEffect &e = t.effects[size_t(page_)];
	const int at = efEffect * (page_ + 1), type = e.on ? e.type : kNothing;
	choice(x, y, w, "", at + efType, nameIn(kinds, type));
	about(x, y, w, aboutIn(kinds, type));
	const auto text = [&](int most) {
		const Rect f { x, y, w, h * float(most) };
		button(f, edText, "", typing_ == at + efText, true, at + efText);
		std::string s = e.text + (typing_ == at + efText && int(real_ * 2) % 2 ? "|" : "");
		float q = z;
		std::vector<std::string> lines = t_.wrap(Font::Body, q, s, f.w - 24 * S);
		while (float(lines.size()) * q * 1.25f > f.h - 14 * S && q > 12 * S) q *= 0.92f, lines = t_.wrap(Font::Body, q, s, f.w - 24 * S);
		if (e.text.empty() && typing_ != at + efText) t_.draw(Font::Body, z, f.x + 12 * S, f.y + 10 * S, tr("Toque aqui para escrever", "Tap here to write", "Toca aquí para escribir"), kDim);
		else
			for (size_t i = 0; i < lines.size(); i++) t_.draw(Font::Body, q, f.x + 12 * S, f.y + 8 * S + float(i) * q * 1.25f, lines[i], kPale);
		y += f.h + g;
	};
	const auto aimed = [&] { // para quem
		row(tr("Para quem", "For whom", "Para quién"), at + efWho, whoName(e.who));
		if (e.who >= 3) row(tr("Lado", "Side", "Bando"), at + efSide, sideName(fieldValue(at + efSide), true));
	};
	switch (type) {
	case eScene:
		text(4);
		row(tr("Quem fala", "Who speaks", "Quién habla"), at + efP1, e.p1 ? fmt(tr("Retrato %d", "Portrait %d", "Retrato %d"), e.p1) : std::string(tr("O herói de quem joga", "The player's hero", "El héroe de quien juega")));
		aimed();
		if (e.p1)
			if (const Art::Pic p = art_->picture(fmt("Portrait%02d.bmp", e.p1 - 1), true, false); p.tex) r_.image(p.tex, x + w - 130 * S, y, 130 * S, 130 * S);
		break;
	case eUnits:
	case eNamed:
		choice(x, y, w, tr("Tropa", "Troop", "Tropa"), at + efCode, codeName(e.code), true);
		if (type == eUnits) row(tr("Quantas", "How many", "Cuántas"), at + efP1, std::to_string(e.p1));
		else text(1);
		row(tr("De quem", "Whose", "De quién"), at + efWho, e.who == 1 ? tr("Quem disparou", "Whoever triggered it", "Quien lo activó") : tr("Um lado", "One side", "Un bando"));
		if (e.who != 1) row(tr("Lado", "Side", "Bando"), at + efSide, fieldValue(at + efSide) >= kNoSide ? std::string(tr("Feras", "Wild beasts", "Fieras")) : sideName(e.side));
		choice(x, y, w, tr("Lugar", "Place", "Lugar"), at + efPlace, spot(fieldValue(at + efPlace)));
		break;
	case eWin:
	case eLose: aimed(); break;
	case eFlag: row(tr("Marca", "Mark", "Marca"), at + efP1, std::to_string(e.p1 + 1)); break;
	case eReveal:
		aimed();
		choice(x, y, w, tr("Lugar", "Place", "Lugar"), at + efPlace, spot(fieldValue(at + efPlace)));
		row(tr("Raio em células", "Radius in cells", "Radio en celdas"), at + efP1, std::to_string(e.p1));
		break;
	case eBlast: {
		const char *const names[] = { tr("Fogo", "Fire", "Fuego"), tr("Gelo", "Ice", "Hielo"), tr("Raio", "Lightning", "Rayo") };
		row(tr("De quê", "Of what", "De qué"), at + efP3, names[std::clamp(e.p3, 0, 2)]);
		choice(x, y, w, tr("Lugar", "Place", "Lugar"), at + efPlace, spot(fieldValue(at + efPlace)));
		break;
	}
	case eDamage: {
		const char *const names[] = { tr("Perfuração", "Piercing", "Perforación"), tr("Gelo", "Cold", "Hielo"), tr("Elétrico", "Electric", "Eléctrico"), tr("Fogo", "Fire", "Fuego"), tr("Magia", "Magic", "Magia"), tr("Esmagamento", "Crushing", "Aplastamiento"), tr("Corte", "Slashing", "Corte") };
		row(tr("Quem", "Who", "Quién"), at + efWho, whoName(e.who));
		if (e.who >= 3) row(tr("Lado", "Side", "Bando"), at + efSide, sideName(fieldValue(at + efSide), true));
		row(tr("Dano", "Damage", "Daño"), at + efP1, std::to_string(e.p1));
		row(tr("Tipo", "Type", "Tipo"), at + efP3, names[std::clamp(e.p3, 0, 6)]);
		choice(x, y, w, tr("Lugar", "Place", "Lugar"), at + efPlace, spot(fieldValue(at + efPlace)));
		row(tr("Raio em células", "Radius in cells", "Radio en celdas"), at + efP2, std::to_string(e.p2));
		break;
	}
	case eSound: {
		const int n = noiseOf(e.text);
		row(tr("Som", "Sound", "Sonido"), at + efText, n < 0 ? e.text : std::string(tr(kNoises[n].pt, kNoises[n].en, kNoises[n].es)));
		break;
	}
	case eRain: row(tr("Chove", "It rains", "Llueve"), at + efP1, e.p1 <= 0 ? tr("Para de chover", "The rain stops", "Deja de llover") : e.p1 == 1 ? tr("Por 10 segundos", "For 10 seconds", "Durante 10 segundos") : tr("Sem parar", "Without stopping", "Sin parar")); break;
	case eDay:
		row(tr("Fica", "It becomes", "Se hace"), at + efP3, e.p3 ? tr("Dia", "Day", "Día") : tr("Noite", "Night", "Noche"));
		if (!e.p3) row(tr("Por quantos segundos", "For how many seconds", "Durante cuántos segundos"), at + efP1, e.p1 ? std::to_string(e.p1) : std::string(tr("Sempre", "Always", "Siempre")));
		break;
	case eClock:
		row(tr("Minutos", "Minutes", "Minutos"), at + efP2, std::to_string(e.p2));
		row(tr("Marca que liga", "Mark it sets", "Marca que activa"), at + efP1, std::to_string(e.p1 + 1));
		break;
	case eCounterOn: row(tr("Contador", "Counter", "Contador"), at + efP1, e.p1 ? tr("Aparece na tela", "Shown on screen", "Aparece en pantalla") : tr("Some da tela", "Hidden", "Desaparece")); break;
	case eCounterSet:
	case eCounterAdd: row(tr("Número", "Number", "Número"), at + efP1, std::to_string(e.p1)); break;
	default: break;
	}
	button({ r.x + r.w - 260 * S, r.y + r.h - 56 * S, 260 * S, 56 * S }, edPane, tr("Pronto", "Done", "Listo"), true, true, eEvents);
}

/// A lista de onde sai a condição, o efeito, a tropa ou a construção.
void Editor::paneCode(Rect r)
{
	const float g = 8 * S, z = 23 * S;
	const bool cond = codeSlot_ == fiCond, effect = codeSlot_ >= efEffect && codeSlot_ % efEffect == efType;
	if (cond || effect) {
		const auto all = cond ? conditions() : effects();
		const int rows = (int(all.size()) + 1) / 2, now = fieldValue(codeSlot_);
		const float w = (r.w - g * 2) / 2, h = std::min(84 * S, (r.h + g) / float(rows) - g);
		for (size_t i = 0; i < all.size(); i++) {
			const Rect q { r.x + float(int(i) / rows) * (w + g * 2), r.y + float(int(i) % rows) * (h + g), w, h };
			button(q, edCodeItem, "", all[i].id == now, true, all[i].id);
			const bool two = all[i].about[0] != 0;
			t_.draw(Font::Bold, z, q.x + 16 * S, q.y + (two ? h * 0.12f : (h - z * 1.2f) / 2), t_.fit(Font::Bold, z, all[i].name, w - 30 * S), kPale);
			if (two) t_.draw(Font::Body, z * 0.84f, q.x + 16 * S, q.y + h * 0.12f + z * 1.35f, t_.fit(Font::Body, z * 0.84f, all[i].about, w - 30 * S), kDim);
		}
		return;
	}
	const bool troops = codeSlot_ >= efEffect || !codeIsHouse(fieldValue(fiCond)), any = codeSlot_ == fiCode;
	const int n = (troops ? 1 : 4) + int(races().size()), cols = 7;
	const float w = (r.w - g * float(cols - 1)) / float(cols), h = 42 * S;
	codeGroup_ = std::clamp(codeGroup_, 0, n - 1);
	for (int i = 0; i < n; i++) button({ r.x + float(i % cols) * (w + g), r.y + float(i / cols) * (h + g), w, h }, edCodeGroup, rosterName(troops, i), codeGroup_ == i, true, i);
	float y = r.y + float((n + cols - 1) / cols) * (h + g) + 10 * S;
	const std::vector<Entry> list = roster(troops, codeGroup_);
	const float c = 124 * S, by = r.y + r.h - 54 * S;
	const int pc = int((r.w + g) / (c + g)), pr = std::max(1, int((by - y) / (c + 22 * S + g))), per = pc * pr;
	page_ = std::clamp(page_, 0, std::max(0, (int(list.size()) - 1) / per));
	for (int i = 0; i < per; i++) {
		const size_t k = size_t(page_ * per + i);
		if (k >= list.size()) break;
		const Rect q { r.x + float(i % pc) * (c + g), y + float(i / pc) * (c + g + 22 * S), c, c };
		iconButton(q, edCodeItem, 0, true, i32(list[k].code.v) == fieldValue(codeSlot_));
		buttons_.back().arg = i32(list[k].code.v);
		drawPicture(troops ? kArmy : kBuilding, list[k].code, { q.x + 3 * S, q.y + 3 * S, c - 6 * S, c - 6 * S });
		t_.draw(Font::Body, 18 * S, q.x + c / 2, q.y + c, t_.fit(Font::Body, 18 * S, list[k].name, c), kPale, Align::Center);
	}
	if (any) button({ r.x, by, 260 * S, 52 * S }, edCodeItem, tr("Qualquer uma", "Any of them", "Cualquiera"), fieldValue(codeSlot_) == 0, true, 0);
	if (int(list.size()) > per) button({ r.x + r.w - 260 * S, by, 120 * S, 52 * S }, edPage, "<", false, page_ > 0, -1), button({ r.x + r.w - 130 * S, by, 130 * S, 52 * S }, edPage, ">", false, (page_ + 1) * per < int(list.size()), 1);
}

void Editor::paneCheck(Rect r)
{
	const float z = 25 * S;
	if (problems_.empty()) {
		t_.draw(Font::Title, z * 1.5f, r.x + r.w / 2, r.y + r.h * 0.35f, tr("Tudo certo", "All good", "Todo bien"), rgb(0xB8F090), Align::Center);
		t_.draw(Font::Body, z, r.x + r.w / 2, r.y + r.h * 0.35f + z * 2.4f, tr("Os lados cabem no mapa, se alcançam e têm minas por perto.", "The sides fit on the map, can reach each other and have mines nearby.", "Los bandos caben en el mapa, se alcanzan y tienen minas cerca."), kDim, Align::Center);
	}
	const int per = 7, pages = std::max(1, (int(problems_.size()) + per - 1) / per);
	page_ = std::clamp(page_, 0, pages - 1);
	const float h = (r.h - 70 * S) / float(per);
	for (int k = 0; k < per; k++) {
		const size_t i = size_t(page_ * per + k);
		if (i >= problems_.size()) break;
		const Problem &p = problems_[i];
		const float y = r.y + float(k) * h, go = p.cx >= 0 ? 190 * S : 0;
		r_.rect(r.x, y, r.w, h - 10 * S, rgb(0x000000, 90)), r_.rect(r.x, y, 6 * S, h - 10 * S, p.grave ? kBad : kWarn);
		const auto lines = t_.wrap(Font::Body, z, p.text, r.w - go - 40 * S);
		float ty = y + (h - 10 * S - float(std::min<size_t>(2, lines.size())) * z * 1.2f) / 2;
		for (size_t l = 0; l < lines.size() && l < 2; l++) t_.draw(Font::Body, z, r.x + 22 * S, ty, lines[l], p.grave ? kPale : kDim), ty += z * 1.2f;
		if (go > 0) button({ r.x + r.w - go + 10 * S, y + 8 * S, go - 20 * S, h - 26 * S }, edGoto, tr("Ir lá", "Go there", "Ir allí"), false, true, int(i));
	}
	const float by = r.y + r.h - 56 * S;
	if (pages > 1) button({ r.x, by, 90 * S, 56 * S }, edPage, "<", false, page_ > 0, -1), button({ r.x + 100 * S, by, 90 * S, 56 * S }, edPage, ">", false, page_ + 1 < pages, 1);
	button({ r.x + r.w - 260 * S, by, 260 * S, 56 * S }, edPane, tr("Pronto", "Done", "Listo"), true, true, eMenu);
}

void Editor::paneHelp(Rect r)
{
	const std::pair<const char *, const char *> mouse[] = {
		{ tr("Botão esquerdo", "Left button", "Botón izquierdo"), tr("usa a ferramenta; arrastar pinta", "uses the tool; dragging paints", "usa la herramienta; arrastrar pinta") },
		{ tr("Botão direito", "Right button", "Botón derecho"), tr("apaga; no Terreno e nas Peças, copia o que está ali", "erases; with Ground and Pieces, picks up what is there", "borra; en Terreno y Piezas, copia lo que hay ahí") },
		{ tr("Roda, botão do meio", "Wheel, middle button", "Rueda, botón central"), tr("aproxima e afasta; arrasta a vista", "zooms in and out; drags the view", "acerca y aleja; arrastra la vista") },
		{ tr("Setas", "Arrow keys", "Flechas"), tr("movem a vista", "move the view", "mueven la vista") },
		{ "1 – 9, 0", tr("escolhem a ferramenta", "choose the tool", "eligen la herramienta") },
		{ "[  ]", tr("diminuem e aumentam o pincel", "shrink and grow the brush", "reducen y aumentan el pincel") },
		{ "G", tr("grade, e onde não se passa", "grid, and where nobody can walk", "cuadrícula, y por dónde no se pasa") },
		{ "Ctrl+Z, Ctrl+Y", tr("desfaz e refaz", "undo and redo", "deshace y rehace") },
		{ "Ctrl+S", tr("grava", "saves", "guarda") },
		{ "T", tr("testa o mapa numa partida", "tests the map in a match", "prueba el mapa en una partida") },
		{ "Del", tr("apaga o que está escolhido", "deletes what is picked", "borra lo elegido") },
	};
	const std::pair<const char *, const char *> touch[] = {
		{ tr("Um dedo", "One finger", "Un dedo"), tr("usa a ferramenta; arrastar pinta", "uses the tool; dragging paints", "usa la herramienta; arrastrar pinta") },
		{ tr("Dois dedos", "Two fingers", "Dos dedos"), tr("movem a vista e aproximam", "move the view and zoom", "mueven la vista y acercan") },
		{ tr("Segurar e soltar", "Hold and release", "Mantener y soltar"), tr("construções, tropas e baús caem onde o dedo solta", "buildings, troops and chests land where the finger lifts", "edificios, tropas y cofres caen donde se suelta el dedo") },
		{ tr("Mover", "Move", "Mover"), tr("toque escolhe, arrastar muda de lugar; no chão, arrasta a vista", "tap picks, dragging moves it; on the ground, drags the view", "tocar elige, arrastrar lo mueve; en el suelo, arrastra la vista") },
		{ tr("Minimapa", "Minimap", "Minimapa"), tr("toque leva a vista até lá", "tap takes the view there", "tocar lleva la vista allí") },
		{ tr("Voltar", "Back", "Atrás"), tr("solta a escolha ou abre o menu", "drops the pick or opens the menu", "suelta la elección o abre el menú") },
	};
	const float z = 26 * S;
	float y = r.y;
	const auto put = [&](const auto &list) {
		for (const auto &[key, what] : list) t_.draw(Font::Bold, z, r.x, y, key, kAmber), t_.draw(Font::Body, z, r.x + 330 * S, y, t_.fit(Font::Body, z, what, r.w - 330 * S), kPale), y += z * 1.6f;
	};
	if (s_.touch) put(touch);
	else put(mouse);
	y += z * 0.4f;
	for (const std::string &l : t_.wrap(Font::Body, z * 0.95f, tr("O que você ainda não gravou fica num rascunho e volta se o jogo fechar. Um mapa com acontecimentos, ou com construções e tropas de algum lado, tem os lados fixos; nos outros, a partida sorteia o lugar de cada um.", "What you have not saved yet stays in a draft and comes back if the game closes. A map with events, or with buildings or troops that belong to a side, has fixed sides; in the others, the match draws each one's place.", "Lo que aún no guardaste queda en un borrador y vuelve si el juego se cierra. Un mapa con acontecimientos, o con edificios y tropas de algún bando, tiene los bandos fijos; en los demás, la partida sortea el lugar de cada uno."), r.w))
		t_.draw(Font::Body, z * 0.95f, r.x, y, l, kDim), y += z * 1.25f;
	button({ r.x + r.w - 260 * S, r.y + r.h - 56 * S, 260 * S, 56 * S }, edPane, tr("Pronto", "Done", "Listo"), true, true, eMenu);
}

void Editor::paneLeave(Rect r)
{
	const float h = 66 * S, w = (r.w - 24 * S) / 3, by = r.y + r.h - h;
	t_.draw(Font::Body, 28 * S, r.x + r.w / 2, r.y + 50 * S, dirty_ ? tr("Há mudanças que ainda não foram gravadas.", "There are changes that have not been saved.", "Hay cambios sin guardar.") : tr("O mapa está gravado.", "The map is saved.", "El mapa está guardado."), kPale, Align::Center);
	button({ r.x, by, w, h }, edPane, tr("Continuar editando", "Keep editing", "Seguir editando"), false, true, eNone);
	button({ r.x + w + 12 * S, by, w, h }, edLoseQuit, dirty_ ? tr("Sair sem gravar", "Leave without saving", "Salir sin guardar") : tr("Sair", "Leave", "Salir"), !dirty_);
	button({ r.x + (w + 12 * S) * 2, by, w, h }, edSaveQuit, tr("Gravar e sair", "Save and leave", "Guardar y salir"), dirty_, dirty_);
}

void Editor::pressPane(const Button &b)
{
	const auto edit = [&](const std::function<void()> &f) { begin(), f(), moved_ = true, finish(); };
	switch (b.id) {
	case edClose: panel_ = panel_ == eCode ? codeBack_ : panel_ == eEvent ? int(eEvents) : panel_ == eMenu ? int(eNone) : int(eMenu); break;
	case edPane:
		openPane(b.arg, event_);
		break;
	case edDone: aim_ = 0, panel_ = eEvent; break;
	case edTitle: startTyping(fiTitle); break;
	case edText: startTyping(b.arg); break;
	case edTyped: stopTyping(); break;
	case edLess:
	case edMore: // de quem é a tropa que aparece: só faz sentido quem disparou ou um lado
		if (b.arg >= efEffect && b.arg % efEffect == efWho && (fieldValue(b.arg - efWho + efType) == eUnits || fieldValue(b.arg - efWho + efType) == eNamed)) setField(b.arg, fieldValue(b.arg) == 1 ? 3 : 1);
		else step(b.arg, b.id == edMore ? 1 : -1);
		break;
	case edPlace: {
		aim_ = b.arg, panel_ = eNone;
		const int v = fieldValue(b.arg);
		centerOn(float(v % 1024 * kCellW), float(v / 1024 * kCellH));
		break;
	}
	case edCode: codeSlot_ = b.arg, codeBack_ = panel_, panel_ = eCode, codeEffect_ = page_, page_ = 0; break;
	case edCodeGroup: codeGroup_ = b.arg, page_ = 0; break;
	case edCodeItem: setField(codeSlot_, b.arg), panel_ = codeBack_, page_ = codeEffect_; break;
	case edNeed: edit([&] { map_.triggers[size_t(event_)].needs = u16(map_.triggers[size_t(event_)].needs ^ 1 << b.arg); }); break;
	case edEvent: event_ = b.arg, panel_ = eEvent, page_ = 0; break;
	case edNewEvent:
		if (int(map_.triggers.size()) >= kMostEvents) break;
		edit([&] {
			MapTrigger t;
			t.cond = cTime, t.arg = -1, t.amount = 1, t.every = 60, t.side = kNoSide;
			map_.triggers.push_back(t);
		});
		event_ = int(map_.triggers.size()) - 1, panel_ = eEvent, page_ = 0;
		break;
	case edCopyEvent:
		if (int(map_.triggers.size()) < kMostEvents) edit([&] { map_.triggers.insert(map_.triggers.begin() + b.arg + 1, MapTrigger(map_.triggers[size_t(b.arg)])); });
		break;
	case edDropEvent: edit([&] { map_.triggers.erase(map_.triggers.begin() + b.arg); }), event_ = 0; break;
	case edPage:
		if (b.arg >= 100) page_ = b.arg - 100;
		else page_ = std::max(0, page_ + b.arg);
		break;
	case edGoto:
		if (size_t(b.arg) < problems_.size()) centerOn(float(problems_[size_t(b.arg)].cx * kCellW), float(problems_[size_t(b.arg)].cy * kCellH)), panel_ = eNone;
		break;
	case edShift: {
		const size_t i = size_t(b.arg / 16);
		if (i >= map_.starts.size()) break;
		const int what = b.arg % 16 / 2, by = b.arg & 1 ? 1 : -1;
		edit([&] {
			MapStart &s = map_.starts[i];
			const auto turn = [&](int v, int n) { return (v + by + n) % n; };
			if (what == 0) s.race = turn(s.race, int(races().size()));
			else if (what == 1) s.team = turn(std::clamp(s.team, 0, 5), 6);
			else if (what == 2) s.resources = turn(std::clamp(s.resources, 0, 4), 5);
			else if (what == 3) s.ai = turn(std::clamp(s.ai, 0, 7), 8);
			else s.noHero = !s.noHero;
		});
		break;
	}
	case edSaveQuit:
		if (save()) leave = Leave::Quit;
		break;
	case edLoseQuit: dropDraft(), dirty_ = false, leave = Leave::Quit; break;
	default: break;
	}
}
