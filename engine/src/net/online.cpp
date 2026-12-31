#include "net/online.h"
#include "net/wire.h"
#include <SDL.h>

namespace {
// Os mesmos números de Wire.kt.
enum Up : u8 { uHello = 1, uReady, uOrder, uDone, uState, uChat, uBye };
enum Down : u8 { dGo = 1, dTurn, dAsk, dLoad, dChat, dSeats, dAlone };
constexpr u8 kRoom = 0x80; // na lista do turno: não é ordem de um lado, é decisão da sala
} // namespace

bool Online::open(int port, const std::string &token)
{
	if (!link_.open(port)) return false;
	link_.send(uHello, Bytes(token.begin(), token.end()));
	link_.pump();
	return link_.alive();
}

void Online::ready(u32 sum)
{
	Bytes b;
	wire::put32(b, sum);
	link_.send(uReady, b);
	link_.pump();
}

void Online::order(const Cmd &c)
{
	Bytes b;
	wire::put(b, c);
	link_.send(uOrder, b);
	link_.pump();
}

void Online::done(u32 turn, u32 sum)
{
	Bytes b;
	wire::put32(b, turn), wire::put32(b, sum);
	link_.send(uDone, b);
}

void Online::state(u32 turn, const Bytes &world)
{
	Bytes b;
	wire::put32(b, turn);
	b.insert(b.end(), world.begin(), world.end());
	link_.send(uState, b);
	link_.pump();
}

void Online::chat(int scope, const std::string &text)
{
	Bytes b { u8(scope) };
	b.insert(b.end(), text.begin(), text.end());
	link_.send(uChat, b);
	link_.pump();
}

void Online::leave()
{
	link_.send(uBye, {});
	for (int i = 0; i < 50 && link_.alive() && !link_.flushed(); i++) link_.pump(), SDL_Delay(2);
	link_.pump();
	alone = true;
}

void Online::poll()
{
	link_.pump();
	u8 type = 0;
	Bytes b;
	while (link_.next(type, b)) take(type, b);
	if (!link_.alive()) alone = true;
}

void Online::take(u8 type, const Bytes &b)
{
	switch (type) {
	case dGo: started = true; return;
	case dTurn: {
		if (b.size() < 4 || rd32(b.data()) != last_ + 1) return;
		Turn t { ++last_, {} };
		for (size_t at = 4; at + 3 <= b.size();) {
			const u8 who = b[at];
			const size_t n = rd16(&b[at + 1]);
			at += 3;
			if (at + n > b.size()) break;
			Cmd c;
			if (who & kRoom) {
				c.type = CmdType::Seat, c.arg = n && b[at];
				c.player = who & 7, t.orders.push_back(c);
			} else if (wire::get(&b[0] + at, n, c) && c.type != CmdType::Seat) c.player = who, t.orders.push_back(std::move(c));
			at += n;
		}
		turns.push_back(std::move(t));
		return;
	}
	case dAsk: asked = true; return;
	case dLoad:
		if (b.size() < 4) return;
		fresh = { rd32(b.data()), Bytes(b.begin() + 4, b.end()) };
		turns.clear(), last_ = fresh->first; // os que vierem agora já são depois da cópia
		return;
	case dChat:
		if (b.size() >= 2 && heard.size() < 64) heard.push_back({ b[0] & 7, b[1], std::string(b.begin() + 2, b.end()) });
		return;
	case dSeats:
		if (b.size() < seats.size() + 1) return;
		std::copy_n(b.begin(), seats.size(), seats.begin());
		waiting = b[seats.size()];
		return;
	case dAlone: alone = true; return;
	default: return;
	}
}
