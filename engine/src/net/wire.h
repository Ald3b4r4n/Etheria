// As ordens em bytes, como viajam entre os aparelhos de uma partida em rede.
#pragma once
#include "sim/world.h"

namespace wire {
void put32(Bytes &out, u32 v);
/// Uma ordem, sem o jogador: quem diz de quem ela é é a sala.
void put(Bytes &out, const Cmd &c);
bool get(const u8 *p, size_t n, Cmd &c); // falso = cortada ou com sobra
/// As ordens vêm de outro aparelho: só passa o que um jogador poderia mandar, dentro do mapa.
/// Todos os aparelhos fazem a mesma conta, então a ordem recusada some em todos.
bool fair(const World &w, Cmd &c);
} // namespace wire
