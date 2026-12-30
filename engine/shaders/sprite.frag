#version 450
// Um só sombreador para tudo que é desenhado em quadros: cor, imagem, sprite de paleta, texto,
// névoa, anéis e brilhos. Saída com alfa pré-multiplicado.
layout(push_constant) uniform Push { vec4 view; vec4 misc; vec4 layer; } pc; // misc: tempo, largura e altura do mapa em pixels, água; layer.x: camada de detalhe
layout(set = 0, binding = 0) uniform sampler2D tex;
layout(set = 1, binding = 0) uniform sampler2D palette;
layout(set = 2, binding = 0) uniform sampler2D ground;
layout(location = 0) in vec2 uv;
layout(location = 1) in vec4 color;
layout(location = 2) flat in uint mode;
layout(location = 3) in vec2 world;
layout(location = 0) out vec4 result;

vec4 pick(ivec2 p, int row)
{
	int i = int(texelFetch(tex, p, 0).r * 255.0 + 0.5);
	vec4 c = texelFetch(palette, ivec2(i, row), 0);
	c.rgb *= c.a;
	return c;
}

/// Na camada de detalhe a sombra fica de fora: ela já está no mapa, embaixo.
vec4 pickSolid(ivec2 p, int row)
{
	p = clamp(p, ivec2(0), textureSize(tex, 0) - 1);
	int i = int(texelFetch(tex, p, 0).r * 255.0 + 0.5);
	if (pc.layer.x > 0.5 && i >= 0xFA) return vec4(0.0);
	vec4 c = texelFetch(palette, ivec2(i, row), 0);
	c.rgb *= c.a;
	return c;
}

void main()
{
	int kind = int(mode & 255u), row = int(mode >> 8);
	vec4 c = vec4(0.0);
	if (kind == 0) c = vec4(color.rgb * color.a, color.a);
	else if (kind == 1) { // imagem
		c = texture(tex, uv);
		c.rgb *= c.a;
		c *= vec4(color.rgb * color.a, color.a);
	} else if (kind == 2) { // sprite de paleta, 1:1
		c = pick(ivec2(uv), row) * vec4(color.rgb * color.a, color.a);
	} else if (kind == 3) { // texto
		float a = texture(tex, uv).r * color.a;
		c = vec4(color.rgb * a, a);
	} else if (kind == 4) { // névoa: vermelho = visível, verde = explorado
		vec2 f = texture(tex, uv).rg;
		float a = 1.0 - f.g * mix(0.45, 1.0, f.r);
		c = vec4(0.0, 0.0, 0.0, a * color.a);
	} else if (kind == 5) { // sprite de paleta ampliado na interface
		vec2 p = uv - 0.5, t = fract(p);
		ivec2 b = ivec2(floor(p)), hi = textureSize(tex, 0) - 1;
		t = smoothstep(0.0, 1.0, t);
		vec4 x = mix(pick(clamp(b, ivec2(0), hi), row), pick(clamp(b + ivec2(1, 0), ivec2(0), hi), row), t.x);
		vec4 y = mix(pick(clamp(b + ivec2(0, 1), ivec2(0), hi), row), pick(clamp(b + ivec2(1, 1), ivec2(0), hi), row), t.x);
		c = mix(x, y, t.y) * vec4(color.rgb * color.a, color.a);
	} else if (kind == 6) { // anel; row = espessura em centésimos do raio
		float d = length(uv), w = fwidth(d), in0 = 1.0 - float(row) / 100.0;
		float a = smoothstep(in0 - w, in0 + w, d) * (1.0 - smoothstep(1.0 - w * 1.5, 1.0, d)) * color.a;
		c = vec4(color.rgb * a, a);
	} else if (kind == 7) { // brilho somado
		float a = max(0.0, 1.0 - length(uv));
		c = vec4(color.rgb * color.a * a * a, 0.0);
	} else if (kind == 8) { // terreno, com a água em movimento
		vec2 at = uv;
		float wet = 0.0;
		if (pc.misc.w > 0.0) {
			wet = smoothstep(0.35, 0.75, texture(ground, world / pc.misc.yz).r);
			if (wet > 0.0) {
				float t = pc.misc.x;
				vec2 w = vec2(sin(world.y * 0.11 + t * 1.7) + sin(world.x * 0.05 - t * 1.1), cos(world.x * 0.09 + t * 1.3)) * 1.1 * wet;
				at += w / vec2(textureSize(tex, 0));
			}
		}
		c = texture(tex, at);
		if (wet > 0.0) {
			float t = pc.misc.x;
			float s = sin(world.x * 0.07 + t * 1.2 + sin(world.y * 0.13 + t)) * sin(world.y * 0.17 - t * 0.9 + sin(world.x * 0.04));
			float bluish = step(c.r, c.b);
			c.rgb += wet * bluish * max(0.0, s - 0.55) * 0.35;
		}
		c = vec4(c.rgb * color.rgb, 1.0);
	} else if (kind == 9) { // disco cheio
		float d = length(uv), w = fwidth(d);
		float a = (1.0 - smoothstep(1.0 - w * 1.5, 1.0, d)) * color.a;
		c = vec4(color.rgb * a, a);
	} else if (kind == 10) { // imagem somada
		c = texture(tex, uv);
		c = vec4(c.rgb * c.a * color.rgb * color.a, 0.0);
	} else if (kind == 11) { // sprite de paleta somado (chamas, raios)
		c = pick(ivec2(uv), row);
		c = vec4(c.rgb * color.rgb * color.a, 0.0);
	} else if (kind == 12) { // só a silhueta
		c = pick(ivec2(uv), row);
		float a = step(0.6, c.a) * color.a;
		c = vec4(color.rgb * a, a);
	} else if (kind == 13) { // sprite de paleta com mais pixels que o mapa
		vec2 k = max(abs(dFdx(uv)), abs(dFdy(uv)));
		float big = max(k.x, k.y);
		if (big > 1.15) { // reduzido: média do que cai no pixel
			int n = clamp(int(ceil(big)), 2, 4);
			for (int y = 0; y < n; y++)
				for (int x = 0; x < n; x++) c += pickSolid(ivec2(floor(uv + ((vec2(x, y) + 0.5) / float(n) - 0.5) * k)), row);
			c /= float(n * n);
		} else {
			vec2 p = uv - 0.5, t = fract(p);
			ivec2 b = ivec2(floor(p));
			c = mix(mix(pickSolid(b, row), pickSolid(b + ivec2(1, 0), row), t.x), mix(pickSolid(b + ivec2(0, 1), row), pickSolid(b + ivec2(1, 1), row), t.x), t.y);
		}
		c *= vec4(color.rgb * color.a, color.a);
	}
	// Na camada de detalhe, o que não é dela só abre passagem: ali aparece o mapa ampliado.
	if (pc.layer.x > 0.5 && kind != 13) c = vec4(0.0, 0.0, 0.0, max(c.a, max(c.r, max(c.g, c.b))));
	result = c;
}
