// Ocupação de células, regiões alcançáveis e busca de caminho (A* em 8 direções).
#include "sim/world.h"

const int kDirX[8] = { 0, 1, 1, 1, 0, -1, -1, -1 }, kDirY[8] = { -1, -1, 0, 1, 1, 1, 0, -1 };

int dirTo(int dx, int dy)
{
	// As células têm 32x24, então a inclinação é medida em pixels.
	int ax = std::abs(dx), ay = std::abs(dy);
	if (!ax && !ay) return 4;
	bool diag = ax * 5 > ay * 2 && ay * 5 > ax * 2;
	if (diag) return dx > 0 ? (dy < 0 ? 1 : 3) : (dy < 0 ? 7 : 5);
	return ax > ay ? (dx > 0 ? 2 : 6) : (dy < 0 ? 0 : 4);
}

bool World::passable(int layer, int cx, int cy) const
{
	if (!in(cx, cy)) return false;
	if (layer == 1) return true;
	size_t i = at(cx, cy);
	if (building[i]) return false;
	return ground[i] == kFree || (layer >= 2 && ground[i] == kWater);
}

bool World::freeFor(const Ent &e, int cx, int cy) const
{
	if (!passable(unit(e).layer, cx, cy)) return false;
	EntId o = layerOf(e)[at(cx, cy)];
	return !o || o == e.id;
}

bool World::nearestFree(const Ent &e, int &cx, int &cy, int maxR) const
{
	int layer = unit(e).layer;
	for (int r = 0; r <= maxR; r++) {
		int best = 1 << 30, bx = 0, by = 0;
		for (int y = cy - r; y <= cy + r; y++)
			for (int x = cx - r; x <= cx + r; x += (y == cy - r || y == cy + r || r == 0) ? 1 : 2 * r) {
				if (!freeFor(e, x, y) || (!e.hidden && !sameRegion(layer, e.cx, e.cy, x, y))) continue;
				int d = (x - cx) * (x - cx) + (y - cy) * (y - cy);
				if (d < best) best = d, bx = x, by = y;
			}
		if (best < 1 << 30) {
			cx = bx, cy = by;
			return true;
		}
	}
	return false;
}

void World::relabel()
{
	regionDirty_ = false;
	std::vector<u32> todo;
	for (int k = 0; k < 2; k++) {
		int layer = k ? 2 : 0;
		auto &r = region_[size_t(k)];
		r.assign(size_t(w * h), 0);
		u16 label = 0;
		for (u32 s = 0; s < u32(w * h); s++) {
			if (r[s] || !passable(layer, int(s) % w, int(s) / w)) continue;
			r[s] = ++label;
			todo.assign(1, s);
			while (!todo.empty()) {
				u32 c = todo.back();
				todo.pop_back();
				int x = int(c) % w, y = int(c) / w;
				for (int d = 0; d < 8; d++) {
					int nx = x + kDirX[d], ny = y + kDirY[d];
					if (!passable(layer, nx, ny) || r[at(nx, ny)]) continue;
					if ((d & 1) && (!passable(layer, nx, y) || !passable(layer, x, ny))) continue;
					r[at(nx, ny)] = label;
					todo.push_back(u32(at(nx, ny)));
				}
			}
		}
	}
}

bool World::sameRegion(int layer, int ax, int ay, int bx, int by) const
{
	if (!in(ax, ay) || !in(bx, by)) return false;
	if (layer == 1) return true;
	if (regionDirty_) const_cast<World *>(this)->relabel();
	const auto &r = region_[layer ? 1 : 0];
	u16 a = r[at(ax, ay)];
	return a && a == r[at(bx, by)];
}

bool World::findPath(Ent &e, int x0, int y0, int x1, int y1, int reach)
{
	const int layer = unit(e).layer;
	auto &occ = layerOf(e);
	const u32 start = u32(at(e.cx, e.cy));
	e.path.clear();
	if (pathBudget_ <= 0) {
		e.waitUntil = now + 1;
		return false;
	}
	// Uma unidade presa dentro de uma base nova precisa poder sair dela.
	const bool trapped = !passable(layer, e.cx, e.cy);
	// Menor folga em volta do alvo que ainda tem célula livre e alcançável.
	int slack = -1;
	for (int r = reach; r <= reach + 12 && slack < 0; r++)
		for (int y = y0 - r; y <= y1 + r && slack < 0; y++)
			for (int x = x0 - r; x <= x1 + r; x++) {
				bool edge = x == x0 - r || x == x1 + r || y == y0 - r || y == y1 + r;
				if (r > reach && !edge) continue;
				if (freeFor(e, x, y) && (trapped || sameRegion(layer, e.cx, e.cy, x, y))) {
					slack = r;
					break;
				}
			}
	const bool reachable = slack == reach;
	if (slack < 0) {
		if (trapped) return false;
		// Alvo em outra região: anda até a célula alcançável mais próxima dele.
		int best = 1 << 30, bx = 0, by = 0, mx = (x0 + x1) / 2, my = (y0 + y1) / 2;
		for (int y = std::max(0, my - 60); y < std::min(h, my + 60); y++)
			for (int x = std::max(0, mx - 60); x < std::min(w, mx + 60); x++) {
				int d = (x - mx) * (x - mx) + (y - my) * (y - my);
				if (d < best && freeFor(e, x, y) && sameRegion(layer, e.cx, e.cy, x, y)) best = d, bx = x, by = y;
			}
		if (best == 1 << 30) return false;
		x0 = x1 = bx, y0 = y1 = by, slack = 0;
	}
	auto heur = [&](int x, int y) {
		int dx = std::max({ x0 - slack - x, x - x1 - slack, 0 }), dy = std::max({ y0 - slack - y, y - y1 - slack, 0 });
		return 10 * std::max(dx, dy) + 4 * std::min(dx, dy);
	};
	if (nodes_.size() != size_t(w * h)) nodes_.assign(size_t(w * h), {});
	stamp_++;
	heap_.clear();
	auto push = [&](int f, u32 c) {
		heap_.push_back({ f, c });
		std::push_heap(heap_.begin(), heap_.end(), std::greater<> {});
	};
	nodes_[start] = { stamp_, 0, start, false };
	push(heur(e.cx, e.cy), start);
	u32 goal = start, nearest = start;
	int nearestH = heur(e.cx, e.cy), seen = 0;
	bool found = false;
	while (!heap_.empty() && seen < 24000) {
		std::pop_heap(heap_.begin(), heap_.end(), std::greater<> {});
		u32 c = heap_.back().second;
		heap_.pop_back();
		Node &n = nodes_[c];
		if (n.closed) continue;
		n.closed = true;
		seen++;
		int x = int(c) % w, y = int(c) / w, hc = heur(x, y);
		if (hc == 0 && (c == start || freeFor(e, x, y))) {
			goal = c;
			found = true;
			break;
		}
		if (hc < nearestH) nearestH = hc, nearest = c;
		for (int d = 0; d < 8; d++) {
			int nx = x + kDirX[d], ny = y + kDirY[d];
			if (!in(nx, ny)) continue;
			bool ok = passable(layer, nx, ny);
			if (!ok && !(trapped && ground[at(nx, ny)] == kFree)) continue;
			if ((d & 1) && !trapped && (!passable(layer, nx, y) || !passable(layer, x, ny))) continue;
			u32 k = u32(at(nx, ny));
			int step = (d & 1) ? 14 : 10;
			if (!ok) step += 30;
			if (EntId o = occ[k]; o && o != e.id) {
				const Ent *b = get(o);
				if (b && !b->moving && b->path.empty()) step += seen <= 9 ? 200 : 45;
				else step += 6;
			}
			Node &m = nodes_[k];
			int g = n.g + step;
			if (m.stamp == stamp_ && (m.closed || m.g <= g)) continue;
			m = { stamp_, g, c, false };
			push(g + heur(nx, ny), k);
		}
	}
	pathBudget_ -= seen;
	if (!found) goal = nearest;
	for (u32 c = goal; c != start; c = nodes_[c].from) e.path.push_back(c);
	return found && reachable;
}

void World::stopMoving(Ent &e)
{
	e.path.clear();
	e.goalX = e.goalY = -1;
	e.stuck = 0;
}

void World::stepMove(Ent &e)
{
	int left = has(e, stFrozen) || has(e, stStun) ? 0 : (18 * 256 + speedOf(e) * 1638) / kTicksPerSecond;
	while (left > 0) {
		i32 tx = (e.cx * kCellW + kCellW / 2) << 8, ty = (e.cy * kCellH + kCellH / 2) << 8;
		i32 dx = tx - e.x, dy = ty - e.y;
		if (!dx && !dy) {
			e.moving = false;
			if (e.path.empty()) return;
			int nx = int(e.path.back()) % w, ny = int(e.path.back()) / w;
			bool leaving = !passable(unit(e).layer, e.cx, e.cy) && in(nx, ny) && ground[at(nx, ny)] == kFree;
			if (std::max(std::abs(nx - e.cx), std::abs(ny - e.cy)) != 1 || (!passable(unit(e).layer, nx, ny) && !leaving)) {
				e.path.clear();
				return;
			}
			auto &occ = layerOf(e);
			if (Ent *o = get(occ[at(nx, ny)]); o && o != &e) {
				bool friendly = allied(o->owner, e.owner);
				size_t mine = at(e.cx, e.cy), his = at(nx, ny);
				if (friendly && !o->moving && !o->path.empty() && o->path.back() == mine) {
					// Os dois querem o lugar um do outro: trocam.
					std::swap(occ[mine], occ[his]);
					o->path.pop_back(), e.path.pop_back();
					std::swap(o->cx, e.cx), std::swap(o->cy, e.cy);
					o->moving = e.moving = true;
					e.dir = u8(dirTo(e.cx - o->cx, e.cy - o->cy));
					o->dir = u8((e.dir + 4) & 7);
					continue;
				}
				if (friendly && !o->moving && o->path.empty() && !o->strikeAt && (o->order.act == Act::Idle && !o->foe)) {
					// Uma unidade parada abre passagem.
					for (int k = 0; k < 8; k++) {
						int d = (dirTo(nx - e.cx, ny - e.cy) + (k & 1 ? k / 2 + 1 : -k / 2) + 10) & 7;
						int fx = nx + kDirX[d], fy = ny + kDirY[d];
						if ((fx == e.cx && fy == e.cy) || !freeFor(*o, fx, fy)) continue;
						if (e.path.size() > 1 && e.path[e.path.size() - 2] == at(fx, fy)) continue;
						occ[his] = 0;
						o->cx = i16(fx), o->cy = i16(fy);
						occ[at(fx, fy)] = o->id;
						o->dir = u8(d);
						o->moving = true;
						break;
					}
				}
				if (++e.stuck % 8 == 0) e.path.clear(), e.waitUntil = now + 2 + rng.range(0, 6);
				return;
			}
			e.path.pop_back();
			occ[at(e.cx, e.cy)] = 0;
			e.dir = u8(dirTo(nx - e.cx, ny - e.cy));
			e.cx = i16(nx), e.cy = i16(ny);
			occ[at(nx, ny)] = e.id;
			e.moving = true;
			if (e.stuck) e.stuck--;
			continue;
		}
		i64 d2 = i64(dx) * dx + i64(dy) * dy;
		i32 d = 1;
		for (i64 lo = 0, hi = 60000; lo <= hi;) {
			i64 m = (lo + hi) / 2;
			if (m * m <= d2) d = i32(std::max<i64>(m, 1)), lo = m + 1;
			else hi = m - 1;
		}
		if (d <= left) {
			e.x = tx, e.y = ty;
			left -= d;
			if (e.path.empty()) e.moving = false;
		} else {
			e.x += i32(i64(dx) * left / d);
			e.y += i32(i64(dy) * left / d);
			left = 0;
		}
	}
}

void World::base(const Ent &e, int &x0, int &y0, int &x1, int &y1) const
{
	if (e.kind == Kind::Unit) {
		x0 = x1 = e.cx, y0 = y1 = e.cy;
		return;
	}
	const BuildDef &b = build(e);
	x0 = baseLeft(e.cx, b.w), y0 = e.cy, x1 = x0 + b.w - 1, y1 = y0 + b.h - 1;
}

int World::distance(const Ent &a, const Ent &b) const
{
	int ax0, ay0, ax1, ay1, bx0, by0, bx1, by1;
	base(a, ax0, ay0, ax1, ay1);
	base(b, bx0, by0, bx1, by1);
	return std::max({ bx0 - ax1, ax0 - bx1, by0 - ay1, ay0 - by1, 0 });
}

bool World::goTo(Ent &e, int x0, int y0, int x1, int y1, int reach)
{
	int gap = std::max({ x0 - e.cx, e.cx - x1, y0 - e.cy, e.cy - y1, 0 });
	if (gap <= reach) {
		e.path.clear();
		if (!e.moving) {
			stopMoving(e);
			return true;
		}
		return false;
	}
	int gx = (x0 + x1) / 2, gy = (y0 + y1) / 2;
	bool changed = std::abs(gx - e.goalX) + std::abs(gy - e.goalY) > (gap > 12 ? 4 : 1);
	if ((e.path.empty() || changed) && now >= e.waitUntil) {
		e.goalX = gx, e.goalY = gy;
		e.waitUntil = now + 4;
		if (!findPath(e, x0, y0, x1, y1, reach) && e.path.empty() && pathBudget_ > 0) {
			e.waitUntil = now + 8 + rng.range(0, 8);
			if (e.stuck < 250) e.stuck = u8(e.stuck + 12);
		}
	}
	return false;
}
