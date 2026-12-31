#include "net/wire.h"

namespace {
constexpr size_t kMostIds = 1024;

/// Sete bits por byte, com o sinal no primeiro: a maioria dos números cabe em um ou dois.
void putInt(Bytes &out, int v)
{
	u32 z = (u32(v) << 1) ^ u32(v >> 31);
	for (; z > 127; z >>= 7) out.push_back(u8(z | 128));
	out.push_back(u8(z));
}

struct In {
	const u8 *p, *end;
	bool ok = true;
	u8 byte()
	{
		if (p >= end) return ok = false, u8(0);
		return *p++;
	}
	u32 word()
	{
		if (end - p < 4) return ok = false, 0u;
		p += 4;
		return rd32(p - 4);
	}
	int num()
	{
		u32 z = 0;
		for (int shift = 0; shift < 35; shift += 7) {
			const u8 b = byte();
			z |= u32(b & 127) << shift;
			if (!(b & 128)) return int(z >> 1 ^ (0u - (z & 1)));
		}
		return ok = false, 0;
	}
};
} // namespace

namespace wire {
void put32(Bytes &out, u32 v)
{
	for (int i = 0; i < 4; i++) out.push_back(u8(v >> (8 * i)));
}

void put(Bytes &out, const Cmd &c)
{
	const Order &o = c.order;
	const bool order = o.act != Act::Idle || o.target || o.x || o.y || o.code.v || o.arg;
	out.push_back(u8(c.type));
	out.push_back(u8(c.queued | c.together << 1 | order << 2 | (c.code.v != 0) << 3));
	out.push_back(u8(u8(c.form) | c.turn << 4));
	putInt(out, c.arg), putInt(out, c.x), putInt(out, c.y);
	if (c.code.v) put32(out, c.code.v);
	if (order) out.push_back(u8(o.act)), put32(out, o.target), putInt(out, o.x), putInt(out, o.y), put32(out, o.code.v), out.push_back(o.arg);
	const size_t n = std::min(c.ids.size(), kMostIds);
	putInt(out, int(n));
	for (size_t i = 0; i < n; i++) put32(out, c.ids[i]);
}

bool get(const u8 *p, size_t size, Cmd &c)
{
	In in { p, p + size };
	c = {};
	const u8 type = in.byte(), flags = in.byte(), shape = in.byte();
	c.type = CmdType(type);
	c.queued = flags & 1, c.together = flags & 2;
	c.form = Form(shape & 15), c.turn = shape >> 4;
	c.arg = in.num(), c.x = in.num(), c.y = in.num();
	if (flags & 8) c.code.v = in.word();
	if (flags & 4) {
		Order &o = c.order;
		o.act = Act(in.byte()), o.target = in.word();
		const int x = in.num(), y = in.num();
		o.x = i16(std::clamp(x, 0, 32767)), o.y = i16(std::clamp(y, 0, 32767));
		o.code.v = in.word(), o.arg = in.byte();
	}
	const int n = in.num();
	if (!in.ok || n < 0 || size_t(n) > kMostIds || size_t(in.end - in.p) != size_t(n) * 4) return false;
	c.ids.resize(size_t(n));
	for (EntId &id : c.ids) id = in.word();
	return in.ok;
}

bool fair(const World &w, Cmd &c)
{
	switch (c.type) {
	case CmdType::Order: case CmdType::Produce: case CmdType::CancelItem: case CmdType::Rally: case CmdType::Demolish: case CmdType::Spend: case CmdType::Eject:
	case CmdType::Trade: case CmdType::Resign: case CmdType::Mood: case CmdType::Loop: case CmdType::Mend: case CmdType::Give: case CmdType::Pack: case CmdType::Quest: break;
	default: return false; // trapaças, marcas do cenário e o que só a sala decide
	}
	if (c.player >= kMaxPlayers || w.players[c.player].ctl != Ctl::Human || w.players[c.player].defeated) return false;
	if (c.form >= Form::kCount || c.turn > 7 || c.order.act > Act::Visit) return false;
	if (c.type == CmdType::Spend && (c.arg < 0 || (c.arg >= 10 + kSkills && c.arg != 100))) return false;
	if (c.order.act == Act::Cast && c.order.arg >= kSpells) return false;
	c.order.x = i16(std::clamp<int>(c.order.x, 0, w.w - 1)), c.order.y = i16(std::clamp<int>(c.order.y, 0, w.h - 1));
	std::vector<EntId> once; // a mesma tropa duas vezes na lista ocuparia dois lugares na formação
	for (EntId id : c.ids)
		if (std::find(once.begin(), once.end(), id) == once.end()) once.push_back(id);
	c.ids = std::move(once);
	return true;
}
} // namespace wire
