// Um jogador que só sorteia ordens, certas e erradas: serve para testar a rede e as defesas da simulação.
#pragma once
#include "sim/world.h"

inline Cmd randomOrder(const World &w, int me, Rng &r)
{
	std::vector<const Ent *> mine, others;
	for (int i : w.alive) (w.ents[size_t(i)].owner == me ? mine : others).push_back(&w.ents[size_t(i)]);
	Cmd c;
	c.player = u8(me);
	const auto any = [&](const std::vector<const Ent *> &v) -> const Ent * { return v.empty() ? nullptr : v[size_t(r.range(0, int(v.size()) - 1))]; };
	const Ent *lead = any(mine), *foe = any(others);
	if (!lead) return c;
	c.x = r.range(-2, 14), c.y = r.range(-2, 14), c.arg = r.range(-1, 12);
	c.queued = r.chance(20), c.together = r.chance(70), c.form = Form(r.range(0, int(Form::kCount) - 1)), c.turn = u8(r.range(0, 7));
	if (lead->kind == Kind::Building) {
		c.ids = { lead->id };
		const auto menu = w.menuOf(*lead);
		c.type = menu.empty() || r.chance(20) ? CmdType(r.range(0, int(CmdType::Seat))) : CmdType::Produce;
		if (!menu.empty()) c.code = menu[size_t(r.range(0, int(menu.size()) - 1))].code;
		if (c.type == CmdType::Demolish || c.type == CmdType::Resign) c.type = CmdType::Mend;
		c.order.x = i16(lead->cx + r.range(-9, 9)), c.order.y = i16(lead->cy + r.range(-9, 9));
		return c;
	}
	const int n = r.range(1, 25);
	for (int i = 0; i < n; i++)
		if (const Ent *e = any(mine); e && e->kind == Kind::Unit) c.ids.push_back(e->id);
	c.order.act = Act(r.range(0, int(Act::Visit)));
	c.order.target = foe && r.chance(60) ? foe->id : r.next();
	const Ent *near = r.chance(50) && foe ? foe : lead;
	c.order.x = i16(near->cx + r.range(-6, 6)), c.order.y = i16(near->cy + r.range(-6, 6));
	c.order.arg = u8(c.order.act == Act::Cast ? r.range(0, kSpells - 1) : r.range(0, 1));
	const auto builds = w.buildMenu(me);
	if (!builds.empty()) c.order.code = builds[size_t(r.range(0, int(builds.size()) - 1))].code;
	if (r.chance(8)) c.type = CmdType(r.range(0, int(CmdType::Seat)));
	if (c.type == CmdType::Resign || (c.type == CmdType::Demolish && r.chance(90))) c.type = CmdType::Order;
	if (r.chance(w.chests.empty() ? 1 : 8)) { // mexe nos itens, com o baú mais perto do herói
		const auto slot = [&] { return std::array { int(kSlotWorn), int(kSlotBag), int(kSlotChest), int(kSlotChest) }[size_t(r.range(0, 3))] + r.range(0, 4); };
		c.type = CmdType::Pack, c.arg = r.chance(70) ? int(paMove) : r.range(0, int(paMove)), c.x = slot(), c.y = slot();
		if (const Ent *h = w.get(w.players[size_t(me)].hero)) {
			int best = 1 << 30;
			for (const Chest &o : w.chests)
				if (const int d = std::max(std::abs(o.cx - h->cx), std::abs(o.cy - h->cy)); d < best) best = d, c.order.x = o.cx, c.order.y = o.cy;
			if (best > 1 && r.chance(60)) c.type = CmdType::Order, c.ids = { h->id }, c.order.act = Act::Move;
		}
	}
	if (r.chance(2)) c.order.x = -3000, c.order.y = 32000; // quem tenta quebrar
	return c;
}
