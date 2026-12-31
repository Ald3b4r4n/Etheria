// Adversário do computador. Joga pelas mesmas ordens que o jogador humano.
#pragma once
#include "sim/world.h"

struct Ai {
	World &w;
	int me;
	void think();

private:
	void workers(std::vector<Ent *> &builders);
	void construct(std::vector<Ent *> &idle);
	bool place(Ent &builder, Code c);
	void produce();
	void research();
	void heroWork(Ent &hero, int army);
	bool magic(Ent &hero, int army);
	bool errand(Ent &hero, int army);
	void march(std::vector<Ent *> &army);
	void war(std::vector<Ent *> &army);
	void order(Ent &e, Order o);
	Ent *nearest(int cx, int cy, const std::function<bool(const Ent &)> &ok);
};
