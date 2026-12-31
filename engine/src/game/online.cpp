// A partida em rede na tela: o ritmo dos turnos, a espera pelos outros e a conversa.
#include "game/game.h"
#include "game/ids.h"
#include "net/online.h"
#include "net/wire.h"
#include <SDL.h>

namespace {
constexpr Color kAmber = rgb(0xD9B45B), kPale = rgb(0xF0E4C8), kDim = rgb(0xB0A286);
constexpr size_t kLongest = 120; // letras de um recado

/// As frases prontas viajam só com o número: cada um lê na sua língua.
constexpr int kPhrases = 12;
const char *phrase(int i)
{
	switch (i) {
	case 0: return tr("Preciso de ajuda!", "I need help!", "¡Necesito ayuda!");
	case 1: return tr("Estou a caminho", "On my way", "Voy en camino");
	case 2: return tr("Ataquem agora!", "Attack now!", "¡Ataquen ahora!");
	case 3: return tr("Vamos atacar juntos", "Let's attack together", "Ataquemos juntos");
	case 4: return tr("Recuem!", "Fall back!", "¡Retírense!");
	case 5: return tr("Defendam a base", "Defend the base", "Defiendan la base");
	case 6: return tr("Mande recursos, por favor", "Send resources, please", "Envía recursos, por favor");
	case 7: return tr("Esperem um pouco", "Wait a moment", "Esperen un momento");
	case 8: return tr("Sim", "Yes", "Sí");
	case 9: return tr("Não", "No", "No");
	case 10: return tr("Obrigado!", "Thank you!", "¡Gracias!");
	case 11: return tr("Boa partida!", "Good game!", "¡Buena partida!");
	default: return "";
	}
}
std::string shown(const std::string &s)
{
	return s.size() == 2 && s[0] == 1 ? phrase(s[1] - 'a') : s;
}
/// A cor do lado, clareada para se ler em cima do mapa.
Color voiceOf(int color)
{
	const u32 c = kTeamRgb[color];
	const auto up = [](u32 v) { return (v & 255) + (255 - (v & 255)) * 35 / 100; };
	return rgb(up(c >> 16) << 16 | up(c >> 8) << 8 | up(c));
}
/// Tira a última letra, que em UTF-8 pode ocupar vários bytes.
void backspace(std::string &s)
{
	while (!s.empty() && (u8(s.back()) & 0xC0) == 0x80) s.pop_back();
	if (!s.empty()) s.pop_back();
}
} // namespace

bool Game::online() const { return net && !net->alone; }

/// O mapa abriu e os desenhos estão prontos: avisa a sala.
void Game::netReady()
{
	if (net) net->ready(world.checksum());
}

/// Joga os turnos que a sala mandou. O relógio daqui só dita o ritmo entre um e outro.
void Game::netStep(double dt)
{
	net->poll();
	hear();
	if (net->fresh) {
		World w;
		if (w.load(rules_, net->fresh->second) && w.sound()) {
			world = std::move(w);
			looks_.clear(), fx_.clear(), effects_.clear();
			left_ = 0, turn_ = net->fresh->first, acc_ = 0;
			say(tr("Partida alinhada com a dos outros", "Match lined up with the others", "Partida alineada con la de los demás"), rgb(0x9AD0FF));
		} else net->alone = true;
		net->fresh.reset();
	}
	if (net->alone) return netOver();
	if (!net->started) return;
	if (net->asked && !left_) netCopy();
	const int stock = int(net->turns.size()) * kTurnTicks + left_;
	const auto begun = SDL_GetPerformanceCounter();
	const bool rush = stock > secs(5); // voltando de longe: corre sem mostrar o caminho
	acc_ += rush ? 1 : dt * (stock > 24 ? 2 : stock > 7 ? 1.12 : 1);
	const double step = 1.0 / kTicksPerSecond;
	for (int n = 0; acc_ >= step && n < 400; n++) {
		if (!left_) {
			if (net->turns.empty()) {
				acc_ = step; // sem turno novo, o mundo fica parado no fim do passo
				break;
			}
			Online::Turn t = std::move(net->turns.front());
			net->turns.pop_front();
			turn_ = t.n, left_ = kTurnTicks;
			world.events.clear();
			for (Cmd &c : t.orders)
				if (c.type == CmdType::Seat || wire::fair(world, c)) world.command(c);
			if (!rush) consumeEvents();
		}
		acc_ -= step;
		world.tick();
		if (rush) std::erase_if(world.events, [](const Event &e) { return e.type != Ev::Win && e.type != Ev::Lose; });
		consumeEvents();
		if (--left_) continue;
		if (turn_ % kProofTurns == 0) net->done(turn_, world.checksum());
		if (net->asked) netCopy();
		if (rush && double(SDL_GetPerformanceCounter() - begun) / double(SDL_GetPerformanceFrequency()) > 0.03) {
			acc_ = 0;
			break;
		}
	}
	world.events.clear();
	dry_ = stock ? 0 : dry_ + dt;
}

/// A sala pediu a partida como ela está agora, para outro aparelho.
void Game::netCopy()
{
	Bytes b;
	world.save(b);
	net->state(turn_, b), net->asked = false;
}

/// A sala acabou: a partida segue aqui, com a máquina no lugar dos outros.
void Game::netOver()
{
	if (netGone_) return;
	netGone_ = true, left_ = 0, dry_ = 0, typing_ = false;
	SDL_StopTextInput();
	for (int i = 0; i < kMaxPlayers; i++)
		if (i != me && world.players[size_t(i)].ctl == Ctl::Human) {
			Cmd c;
			c.type = CmdType::Seat, c.player = u8(i), c.arg = 1;
			world.command(c);
		}
	if (!resultShown_) say(tr("A sala acabou. A máquina assumiu os outros lados", "The room is gone. The computer took over the other sides", "La sala terminó. La máquina asumió los otros bandos"), rgb(0xFFB060));
}

/// O que chegou da sala e não é turno: recados e quem está em cada lugar.
void Game::hear()
{
	for (const Online::Chat &c : net->heard) {
		const Player &p = world.players[size_t(c.from)];
		const std::string text = shown(c.text);
		if (text.empty()) continue;
		const char *to = c.scope == 1 ? tr(" (aliados)", " (allies)", " (aliados)") : c.scope == 2 ? tr(" (inimigos)", " (enemies)", " (enemigos)") : "";
		talks_.push_back({ c.from, fmt("%s%s: ", p.name.c_str(), to) + text });
		if (talks_.size() > 40) talks_.erase(talks_.begin());
		say(talks_.back().text, voiceOf(p.color));
		messages_.back().age = -5; // fica mais tempo que os avisos
		if (c.from != me) a_.play("Click1.wav", 0.7f);
	}
	net->heard.clear();
	for (int i = 0; i < kMaxPlayers; i++) {
		u8 &was = seats_[size_t(i)];
		const u8 now = net->seats[size_t(i)];
		if (was == now) continue;
		const char *name = world.players[size_t(i)].name.c_str();
		if (i != me && net->started) {
			if (now == Online::seAway) say(fmt(tr("%s caiu. A máquina assumiu o lugar", "%s dropped. The computer took over", "%s se desconectó. La máquina tomó su lugar"), name), rgb(0xFFB060));
			else if (now == Online::seLeft) say(fmt(tr("%s saiu da partida", "%s left the match", "%s salió de la partida"), name), rgb(0xFFB060));
			else if (now == Online::seHere && was == Online::seAway) say(fmt(tr("%s voltou", "%s is back", "%s volvió"), name), rgb(0xB8F090));
		}
		was = now;
	}
}

/// O aviso no meio da tela enquanto a partida não anda.
void Game::drawWait()
{
	if (!online() || (net->started && dry_ < 1.2)) return;
	std::string who;
	for (int i = 0; i < kMaxPlayers; i++)
		if (net->waiting >> i & 1) who += (who.empty() ? "" : ", ") + world.players[size_t(i)].name;
	const float W = float(r_.width()), H = float(r_.height()), z = 32 * S;
	const char *head = net->started ? tr("A partida está esperando", "The match is waiting", "La partida está esperando") : tr("Esperando todos abrirem o mapa", "Waiting for everyone to open the map", "Esperando que todos abran el mapa");
	const std::string body = who.empty() ? tr("Sem resposta da sala…", "No answer from the room…", "Sin respuesta de la sala…") : who;
	const float w = std::max(t_.width(Font::Title, z * 1.2f, head), t_.width(Font::Body, z, body)) + 90 * S, h = 150 * S;
	const Rect r { (W - w) / 2, H * 0.32f, w, h };
	frameBox(r, true);
	t_.draw(Font::Title, z * 1.2f, W / 2, r.y + 26 * S, head, kAmber, Align::Center);
	t_.draw(Font::Body, z, W / 2, r.y + 84 * S, body, kPale, Align::Center);
}

// ---------------------------------------------------------------- conversa

void Game::startTyping()
{
	typing_ = true;
	SDL_StartTextInput();
}

void Game::sendChat(int scope)
{
	while (!draft_.empty() && draft_.back() == ' ') draft_.pop_back();
	if (online() && !draft_.empty()) net->chat(scope, draft_);
	draft_.clear(), typing_ = false;
	SDL_StopTextInput();
}

void Game::sendPhrase(int i)
{
	if (online() && i >= 0 && i < kPhrases) net->chat(chatTo_, std::string { 1, char('a' + i) });
	panel_ = kNoPanel;
}

/// O que se digita. Verdadeiro: o jogo não usa a tecla para mais nada.
bool Game::typeEvent(const SDL_Event &e)
{
	if (!typing_) return false;
	if (e.type == SDL_TEXTINPUT) {
		if (draft_.size() + strlen(e.text.text) <= kLongest * 2) draft_ += e.text.text;
		return true;
	}
	if (e.type != SDL_KEYDOWN) return e.type == SDL_KEYUP;
	const int sym = e.key.keysym.sym, mods = e.key.keysym.mod;
	if (sym == SDLK_BACKSPACE) backspace(draft_);
	else if (sym == SDLK_RETURN || sym == SDLK_KP_ENTER) {
		sendChat(mods & KMOD_CTRL ? 1 : mods & KMOD_SHIFT ? 2 : chatTo_);
		if (panel_ == kChat) panel_ = kNoPanel;
	} else if (sym == SDLK_ESCAPE || sym == SDLK_AC_BACK) draft_.clear(), typing_ = false, SDL_StopTextInput();
	return true;
}

/// A linha em que se escreve, quando a janela da conversa não está aberta.
void Game::drawTyping()
{
	if (!typing_ || panel_ == kChat) return;
	const float z = 27 * S, W = float(r_.width()), w = std::min(W * 0.62f, 980 * S), x = (W - w) / 2, y = float(r_.height()) - 330 * S;
	r_.rect(x, y, w, z * 1.9f, rgb(0x000000, 190));
	r_.rect(x, y, w, 2 * S, kAmber), r_.rect(x, y + z * 1.9f, w, 2 * S, kAmber);
	const std::string text = draft_ + (int(real_ * 2) % 2 ? "|" : " ");
	t_.draw(Font::Body, z, x + 16 * S, y + z * 0.32f, text, kPale);
	t_.draw(Font::Body, z * 0.72f, x + 4 * S, y + z * 2.05f, tr("Enter: todos    Ctrl+Enter: aliados    Shift+Enter: inimigos", "Enter: everyone    Ctrl+Enter: allies    Shift+Enter: enemies", "Enter: todos    Ctrl+Enter: aliados    Shift+Enter: enemigos"), kDim);
}

void Game::panelChat(Rect r)
{
	const char *to[] = { tr("Todos", "Everyone", "Todos"), tr("Aliados", "Allies", "Aliados"), tr("Inimigos", "Enemies", "Enemigos") };
	const float g = 10 * S, tw = (r.w - 2 * g) / 3;
	for (int i = 0; i < 3; i++) button({ r.x + float(i) * (tw + g), r.y, tw, 52 * S }, bChatTo, to[i], chatTo_ == i, i != 1 || hasAllies(), i);
	// O que já se disse, do mais novo para trás.
	const float z = 23 * S, top = r.y + 66 * S, field = r.y + 286 * S;
	r_.rect(r.x, top, r.w, field - top - 12 * S, rgb(0x000000, 110));
	float y = field - 18 * S;
	for (size_t i = talks_.size(); i-- > 0;) {
		const auto lines = t_.wrap(Font::Body, z, talks_[i].text, r.w - 24 * S);
		y -= float(lines.size()) * z * 1.25f;
		if (y < top + 4 * S) break;
		for (size_t k = 0; k < lines.size(); k++) t_.draw(Font::Body, z, r.x + 12 * S, y + float(k) * z * 1.25f, lines[k], voiceOf(world.players[size_t(talks_[i].from)].color));
	}
	const float send = 170 * S;
	button({ r.x, field, r.w - send - g, 58 * S }, bChatType, "", typing_);
	const bool hint = draft_.empty() && !typing_;
	t_.draw(Font::Body, 25 * S, r.x + 16 * S, field + 13 * S, hint ? tr("Escrever…", "Write…", "Escribir…") : t_.fit(Font::Body, 25 * S, draft_ + (typing_ && int(real_ * 2) % 2 ? "|" : " "), r.w - send - 50 * S), hint ? kDim : kPale);
	button({ r.x + r.w - send, field, send, 58 * S }, bChatSend, tr("Enviar", "Send", "Enviar"), false, !draft_.empty());
	const float py = field + 74 * S, pw = (r.w - 2 * g) / 3, ph = (r.y + r.h - py - 3 * g) / 4;
	for (int i = 0; i < kPhrases; i++) button({ r.x + float(i % 3) * (pw + g), py + float(i / 3) * (ph + g), pw, ph }, bPhrase, phrase(i), false, true, i);
}
