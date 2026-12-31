#version 450
// Efeitos desenhados por fórmula: explosão, chama, raio, bola de fogo, fumaça, gelo e luz.
// Nada aqui vem do jogo original. Saída com alfa pré-multiplicado; alfa 0 = luz somada.
layout(push_constant) uniform Push { vec4 view; vec4 misc; vec4 layer; } pc; // misc.x: tempo
layout(location = 0) in vec2 uv; // de -1 a 1, nos eixos do quadro
layout(location = 1) in vec4 color;
layout(location = 2) flat in uint mode;
layout(location = 3) in vec2 world;
layout(location = 0) out vec4 result;

const int kBurst = 32, kFlame = 33, kBolt = 34, kComet = 35, kSmoke = 36, kPlume = 37, kShock = 38, kScorch = 39, kSpark = 40, kRune = 41, kBeam = 42,
	kShards = 43, kLight = 44, kChunk = 45, kSlash = 46;

// Sorteio por inteiros: dá o mesmo desenho em qualquer placa (seno varia entre fabricantes).
float hash(ivec2 p)
{
	uint h = uint(p.x) * 1597334673u ^ uint(p.y) * 3812015801u;
	h = (h ^ (h >> 15)) * 0x2c1b3c6du;
	h = (h ^ (h >> 12)) * 0x297a2d39u;
	return float((h ^ (h >> 15)) >> 8) / 16777216.0;
}

float noise(vec2 p)
{
	vec2 f = floor(p), t = p - f;
	ivec2 i = ivec2(f);
	t = t * t * t * (t * (t * 6.0 - 15.0) + 10.0);
	return mix(mix(hash(i), hash(i + ivec2(1, 0)), t.x), mix(hash(i + ivec2(0, 1)), hash(i + ivec2(1, 1)), t.x), t.y);
}

float fbm(vec2 p, int n)
{
	float s = 0.0, a = 0.5, all = 0.0;
	for (int i = 0; i < n; i++) {
		s += a * noise(p), all += a, a *= 0.55;
		p = mat2(1.62, 1.18, -1.18, 1.62) * p + 11.7;
	}
	return s / all;
}

/// Cor pela temperatura: do tom escuro do elemento até o branco.
vec3 blaze(float heat, vec3 tint)
{
	float h = clamp(heat, 0.0, 1.0);
	return pow(max(tint, vec3(0.03)), vec3(2.4 * (1.0 - h) * (1.0 - h) + 0.13)) * smoothstep(0.0, 0.3, h);
}

vec4 burst(vec2 p, float t, float seed)
{
	float grow = 1.0 - pow(1.0 - t, 3.5), R = mix(0.22, 0.86, grow), r = length(p);
	vec2 q = p / R;
	vec2 w = vec2(fbm(q * 1.7 + seed, 3), fbm(q * 1.7 - seed, 3)) - 0.5;
	float n = fbm(q * 2.3 + w * 2.2 + vec2(seed * 1.7, t * 0.9), 4);
	float d = 1.0 - r / R + (n - 0.5) * 1.5;
	float body = smoothstep(0.02, 0.30, d - t * t * 0.55);
	float heat = d * 0.85 + 0.46 - t * 1.45 + (n - 0.5) * 1.1;
	float fire = body * smoothstep(0.05, 0.30, heat);
	float soot = body * color.a * smoothstep(0.10, 0.45, t) * (1.0 - smoothstep(0.55, 1.0, t)) * (1.0 - fire);
	vec3 smoke = mix(vec3(0.03, 0.024, 0.02), vec3(0.17, 0.14, 0.12), clamp(n * 1.5 - 0.35 - p.y * 0.25, 0.0, 1.0));
	fire *= 1.0 - smoothstep(0.6, 0.95, t);
	return vec4(blaze(heat, color.rgb) * fire + smoke * soot, max(soot, fire * 0.82));
}

vec4 flame(vec2 p, float seed)
{
	float t = pc.misc.x * 1.0 + seed, y = (1.0 - p.y) * 0.5; // y: 0 na base, 1 na ponta
	float sway = (noise(vec2(t * 1.3, seed)) - 0.5) * 0.5 * y;
	vec2 q = vec2(p.x + sway, y);
	float n = fbm(vec2(q.x * 2.6 + seed, q.y * 2.0 - t * 1.9), 4), m = fbm(vec2(q.x * 3.4 - seed, q.y * 3.0 - t * 2.9), 3);
	q.x += (m - 0.5) * 0.9 * (0.25 + y);
	float wide = 0.72 * pow(max(0.0, 1.0 - y), 0.75); // larga embaixo, em línguas para cima
	float d = 1.0 - abs(q.x) / max(0.02, wide) + (n - 0.5) * 2.1 - y * 0.75;
	float body = smoothstep(0.0, 0.4, d) * smoothstep(1.0, 0.7, y) * smoothstep(0.0, 0.12, y - 0.32 * p.x * p.x);
	float heat = d * 0.55 + 0.40 - y * 0.5;
	return vec4(blaze(heat, color.rgb) * body, body * 0.7) * color.a;
}

float zig(float x, float s) // linha quebrada, de -0,5 a 0,5
{
	float i = floor(x);
	return mix(hash(ivec2(int(i), int(s))), hash(ivec2(int(i) + 1, int(s))), x - i) - 0.5;
}
float path(float x, float seed) { return zig(x * 0.62, seed) * 0.85 + zig(x * 1.7, seed + 31.0) * 0.46 + zig(x * 4.6, seed + 77.0) * 0.17; }

/// Distância até o risco, contando a inclinação dele, para a grossura não variar.
float stroke(float x, float y, float at, float seed)
{
	float e = 0.02, k = (path(x + e, seed) - path(x - e, seed)) / (2.0 * e);
	return abs(y - at) / sqrt(1.0 + k * k);
}

vec4 bolt(vec2 p, float len, float seed)
{
	float s = p.x * 0.5 + 0.5, x = s * len; // x em meias larguras
	float hold = smoothstep(0.0, 1.2, x) * smoothstep(len, len - 1.2, x);
	float y0 = path(x, seed) * hold, d = stroke(x, p.y, y0, seed);
	float thin = mix(1.0, 0.65, s);
	float core = smoothstep(0.055 * thin, 0.012, d), halo = exp(-d * 9.0) * 0.55 + exp(-d * 30.0) * 0.7;
	for (int i = 0; i < 3; i++) { // galhos
		float r = hash(ivec2(int(seed), 400 + i)), from = (0.12 + 0.24 * float(i) + r * 0.14) * len, run = x - from, reach = 1.4 + r * 2.2;
		if (run <= 0.0 || run >= reach) continue;
		float side = hash(ivec2(int(seed), 500 + i)) < 0.5 ? -1.0 : 1.0, left = 1.0 - run / reach;
		float yb = path(from, seed) * smoothstep(0.0, 1.2, from) + side * run * (0.30 + 0.25 * r) + path(run * 1.6 + 9.0, seed + 5.0 + float(i)) * min(1.0, run) * 0.5;
		float db = abs(p.y - yb) * 0.85;
		core = max(core, smoothstep(0.036, 0.006, db) * left), halo += (exp(-db * 16.0) * 0.4) * left;
	}
	float edge = smoothstep(1.0, 0.7, abs(p.y)) * smoothstep(0.0, 0.25, x) * smoothstep(len, len - 0.15, x);
	halo *= edge, core *= edge;
	return vec4(color.rgb * halo + vec3(core), core * 0.9) * color.a;
}

vec4 comet(vec2 p, float seed)
{
	float t = pc.misc.x, x = (p.x - 0.62) * 2.6, r = length(vec2(x, p.y)); // em meias larguras; a cabeça fica em 0
	float n = fbm(vec2(x * 1.5 + t * 9.0 + seed, p.y * 2.6 + seed), 4);
	float back = clamp(-x / 4.1, 0.0, 1.0), wide = x > 0.0 ? 0.52 : 0.52 * pow(1.0 - back, 0.7);
	float side = x > 0.0 ? r / 0.52 : abs(p.y + (n - 0.5) * 0.7 * back) / max(0.03, wide);
	float d = 1.0 - side + (n - 0.5) * mix(0.55, 1.5, back) - back * 0.35;
	float body = smoothstep(0.0, 0.4, d), heat = d * 0.55 + 0.34 - back * 0.55 + (n - 0.5) * 0.5;
	float head = smoothstep(0.30, 0.0, length(vec2(x - 0.08, p.y)));
	vec3 c = blaze(heat, color.rgb) * body + vec3(head) * 0.55 + color.rgb * exp(-r * 2.6) * 0.4;
	return vec4(c, max(body * 0.7, head)) * color.a;
}

vec4 smoke(vec2 p, float t, float seed)
{
	float n = fbm(p * 1.5 + seed + vec2(0.0, t * 0.8), 4), d = 1.0 - length(p) + (n - 0.5) * 1.2;
	float a = smoothstep(0.12 + 0.45 * t, 0.95, d) * color.a;
	float light = 0.62 + 0.75 * clamp(n * 1.4 - 0.3 - p.y * 0.3, 0.0, 1.0);
	return vec4(color.rgb * light * a, a);
}

vec4 plume(vec2 p, float seed)
{
	float t = pc.misc.x * 0.55 + seed, y = (1.0 - p.y) * 0.5;
	float x = p.x + (noise(vec2(y * 1.6 - t * 0.7, seed)) - 0.5) * 0.9 * y;
	float n = fbm(vec2(x * 1.7 + seed, y * 3.2 - t * 1.7), 4), wide = mix(0.22, 0.8, y);
	float d = 1.0 - abs(x) / wide + (n - 0.5) * 1.5;
	float a = smoothstep(0.05, 0.9, d) * smoothstep(0.0, 0.22, y) * smoothstep(1.0, 0.45, y) * color.a;
	float light = 0.6 + 0.8 * clamp(n * 1.5 - 0.4, 0.0, 1.0);
	return vec4(color.rgb * light * a, a);
}

vec4 shock(vec2 p, float t, float seed)
{
	float r = length(p), R = mix(0.12, 0.93, 1.0 - pow(1.0 - t, 2.4)), n = fbm(p * 7.0 + seed, 3);
	float x = r - R + (n - 0.5) * 0.05; // frente fina, com um rastro que se apaga para dentro
	float front = smoothstep(0.035, 0.0, x) * smoothstep(-0.05, -0.005, x), wake = smoothstep(0.01, -0.01, x) * exp(x * mix(7.0, 13.0, t)) * (0.35 + 0.9 * n);
	float a = (front + wake * 0.45) * (1.0 - t) * smoothstep(1.0, 0.95, r) * color.a;
	return vec4(mix(color.rgb, vec3(1.0), front * 0.55) * a, a * 0.2);
}

vec4 scorch(vec2 p, float t, float seed)
{
	float n = fbm(p * 2.6 + seed, 4), d = 1.0 - length(p) + (n - 0.5) * 1.1;
	float a = smoothstep(0.08, 0.7, d) * color.a, dark = 1.0 - smoothstep(0.1, 0.3, max(color.r, color.b));
	float ember = smoothstep(0.60, 0.72, fbm(p * 7.0 - seed, 3)) * smoothstep(0.15, 0.6, d) * dark * pow(max(0.0, 1.0 - t * 3.0), 2.0);
	return vec4(color.rgb * a + vec3(1.0, 0.36, 0.06) * ember, a);
}

vec4 spark(vec2 p)
{
	float a = pow(max(0.0, 1.0 - abs(p.y)), 2.0) * smoothstep(-1.0, 0.7, p.x) * smoothstep(1.0, 0.7, p.x) * color.a;
	return vec4(mix(color.rgb, vec3(1.0), a * a * 0.8) * a, a * 0.25);
}

/// Círculo de magia no chão: aros, traços que giram e uma estrela, que muda com a semente.
vec4 rune(vec2 p, float t, float seed)
{
	float r = length(p), w = fwidth(r) * 1.2, turn = pc.misc.x * 0.7 + seed;
	float line = smoothstep(w, 0.0, abs(r - 0.93) - 0.008) + smoothstep(w, 0.0, abs(r - 0.74) - 0.006) + smoothstep(w, 0.0, abs(r - 0.34) - 0.005);
	float a = atan(p.y, p.x) + turn, k = 24.0 / 6.2831853, cell = floor(a * k), f = abs(fract(a * k) - 0.5);
	line += step(hash(ivec2(int(mod(cell, 24.0)), int(seed * 91.0))), 0.62) * smoothstep(0.16, 0.10, f) * smoothstep(w, 0.0, abs(r - 0.835) - 0.05);
	const ivec2 stars[5] = ivec2[5](ivec2(8, 3), ivec2(7, 3), ivec2(5, 2), ivec2(9, 4), ivec2(8, 2)); // pontas e salto
	ivec2 star = stars[int(mode >> 8 & 4095u) % 5];
	float half_ = 3.1415927 * float(star.y) / float(star.x);
	for (int i = 0; i < star.x; i++) {
		float g = -turn * 0.6 + float(i) * 6.2831853 / float(star.x);
		line += smoothstep(w, 0.0, abs(dot(p, vec2(cos(g), sin(g))) - 0.74 * cos(half_)) - 0.004) * step(abs(dot(p, vec2(-sin(g), cos(g)))), 0.74 * sin(half_));
	}
	float show = smoothstep(0.0, 0.18, t) * (1.0 - smoothstep(0.6, 1.0, t)), halo = exp(-abs(r - 0.84) * 9.0) * 0.45 + max(0.0, 1.0 - r) * 0.22;
	line = min(line, 1.0);
	return vec4(color.rgb * halo * smoothstep(1.0, 0.94, r) + mix(color.rgb, vec3(1.0), 0.45) * line, line * 0.35) * show * color.a;
}

vec4 beam(vec2 p, float t, float seed)
{
	float y = (1.0 - p.y) * 0.5, x = abs(p.x);
	float ray = fbm(vec2(p.x * 7.0 + seed, y * 1.3 - pc.misc.x * 1.2), 3);
	float wide = mix(0.75, 0.35, t), a = pow(max(0.0, 1.0 - x / wide), 1.6) * (0.35 + ray * 1.1);
	a *= smoothstep(0.0, 0.06, y) * pow(1.0 - y, 0.8) * smoothstep(0.0, 0.12, t) * (1.0 - smoothstep(0.45, 1.0, t)) * color.a;
	return vec4(mix(color.rgb, vec3(1.0), clamp(a * a, 0.0, 0.7)) * a, a * 0.15);
}

/// Estilhaços de gelo saindo do centro.
vec4 shards(vec2 p, float t, float seed)
{
	float r = length(p), grow = 1.0 - pow(1.0 - min(1.0, t * 2.6), 3.0), a = atan(p.y, p.x) * 13.0 / 6.2831853, best = 0.0, lit = 0.0;
	for (int i = -1; i <= 1; i++) {
		float c = floor(a) + float(i), id = mod(c, 13.0), h = hash(ivec2(int(id), int(seed * 57.0))), g = hash(ivec2(int(id) + 40, int(seed * 57.0)));
		float at = (c + 0.3 + 0.4 * g) * 6.2831853 / 13.0, len = (0.38 + 0.58 * h) * grow;
		vec2 dir = vec2(cos(at), sin(at));
		float along = dot(p, dir), off = dot(p, vec2(-dir.y, dir.x)), wide = (0.045 + 0.05 * g) * smoothstep(len, len * 0.45, along) * smoothstep(0.0, 0.16, along);
		float in0 = smoothstep(0.012, -0.012, abs(off) - wide) * step(along, len) * step(0.0, along);
		if (in0 > best) best = in0, lit = off > 0.0 ? 1.0 : 0.45; // cada lasca tem um lado claro
	}
	float fade = 1.0 - smoothstep(0.45, 1.0, t);
	vec3 c = mix(color.rgb * 0.7, vec3(0.95, 1.0, 1.0), lit) * best + color.rgb * exp(-r * 4.5) * (1.0 - t) * 0.9;
	return vec4(c, best * 0.75) * fade * color.a;
}

vec4 slash(vec2 p, float t)
{
	float r = length(p), a = atan(p.y, p.x) / 3.1415927, sweep = mix(-0.9, 1.0, min(1.0, t * 2.2)); // o risco corre pelo arco
	float along = clamp((a + 0.9) / 1.6, 0.0, 1.0), wide = 0.26 * sin(along * 3.1415927);
	float d = 1.0 - abs(r - 0.76) / max(0.001, wide);
	float v = smoothstep(0.0, 0.5, d) * smoothstep(sweep + 0.02, sweep - 0.06, a) * smoothstep(sweep - 1.3, sweep - 0.2, a) * (1.0 - smoothstep(0.4, 1.0, t)) * color.a;
	return vec4(mix(color.rgb, vec3(1.0), clamp(d, 0.0, 1.0) * 0.8) * v, v * 0.5);
}

void main()
{
	int kind = int(mode & 255u), bits = int(mode >> 8);
	float seed = float(bits & 4095), age = float(bits >> 12) / 4095.0, s = seed * 0.37;
	vec4 c = vec4(0.0);
	if (kind == kBurst) c = burst(uv, age, s);
	else if (kind == kFlame) c = flame(uv, s);
	else if (kind == kBolt) c = bolt(uv, float(bits >> 12) / 8.0, seed);
	else if (kind == kComet) c = comet(uv, s);
	else if (kind == kSmoke) c = smoke(uv, age, s);
	else if (kind == kPlume) c = plume(uv, s);
	else if (kind == kShock) c = shock(uv, age, s);
	else if (kind == kScorch) c = scorch(uv, age, s);
	else if (kind == kSpark) c = spark(uv);
	else if (kind == kRune) c = rune(uv, age, s);
	else if (kind == kBeam) c = beam(uv, age, s);
	else if (kind == kShards) c = shards(uv, age, s);
	else if (kind == kLight) {
		float a = max(0.0, 1.0 - length(uv));
		c = vec4(color.rgb * color.a * a * a, 0.0);
	} else if (kind == kChunk) {
		float n = noise(uv * 1.8 + s), a = smoothstep(0.95, 0.75, max(abs(uv.x), abs(uv.y)) + n * 0.35) * color.a;
		c = vec4(color.rgb * (0.6 + 0.6 * step(uv.x + uv.y, 0.0) + n * 0.3) * a, a);
	} else if (kind == kSlash) c = slash(uv, age);
	result = clamp(c, 0.0, 1.0);
}
