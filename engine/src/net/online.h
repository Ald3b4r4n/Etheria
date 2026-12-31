// A partida em rede vista daqui: os turnos que a sala fecha, as ordens que saem e a conversa.
// Quem decide a ordem das coisas é a sala (core/net, no aplicativo); este lado só simula o que ela manda.
#pragma once
#include "net/link.h"
#include "sim/world.h"
#include <deque>
#include <optional>

constexpr int kTurnTicks = 2;    // um turno: 100 ms de partida
constexpr u32 kProofTurns = 10;  // de quantos em quantos turnos os aparelhos comparam a conta

class Online {
public:
	enum Seat : u8 { seNone, seHere, seLoading, seAway, seLeft };
	struct Turn {
		u32 n = 0;
		std::vector<Cmd> orders;
	};
	struct Chat {
		int from = 0, scope = 0; // 0 todos, 1 aliados, 2 inimigos
		std::string text;
	};
	bool open(int port, const std::string &token);
	void ready(u32 sum); // o mapa abriu: espera os outros
	void order(const Cmd &c);
	void done(u32 turn, u32 sum);
	void state(u32 turn, const Bytes &world); // a partida inteira, para quem se perdeu ou voltou
	void chat(int scope, const std::string &text);
	void leave(); // sai de propósito
	void poll();

	bool started = false, alone = false, asked = false; // alone: a sala acabou; asked: a sala quer uma cópia da partida
	std::deque<Turn> turns;
	std::optional<std::pair<u32, Bytes>> fresh; // cópia a carregar no lugar da partida daqui
	std::vector<Chat> heard;
	std::array<u8, kMaxPlayers> seats {};
	u8 waiting = 0; // um bit por lado que a sala está esperando

private:
	void take(u8 type, const Bytes &b);
	Link link_;
	u32 last_ = 0; // o último turno recebido: na volta da ligação a sala pode repetir alguns
};
