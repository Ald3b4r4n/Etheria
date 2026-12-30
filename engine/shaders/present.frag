#version 450
// O mundo pronto, desenhado noutra resolução, levado ao tamanho da tela.
layout(push_constant) uniform Push {
	vec4 src; // tamanho da imagem; z = 1 para pixels nítidos
	vec4 dst; // tamanho da tela
} pc;
layout(set = 0, binding = 0) uniform sampler2D tex;
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 result;

vec3 bicubic(vec2 at)
{
	// Catmull-Rom em 5 leituras.
	vec2 size = pc.src.xy, p = at * size, c = floor(p - 0.5) + 0.5, f = p - c;
	vec2 w0 = f * (-0.5 + f * (1.0 - 0.5 * f)), w1 = 1.0 + f * f * (-2.5 + 1.5 * f);
	vec2 w2 = f * (0.5 + f * (2.0 - 1.5 * f)), w3 = f * f * (-0.5 + 0.5 * f);
	vec2 w12 = w1 + w2, t0 = (c - 1.0) / size, t3 = (c + 2.0) / size, t12 = (c + w2 / w12) / size;
	vec4 s = vec4(texture(tex, vec2(t12.x, t0.y)).rgb, 1.0) * w12.x * w0.y;
	s += vec4(texture(tex, vec2(t0.x, t12.y)).rgb, 1.0) * w0.x * w12.y;
	s += vec4(texture(tex, t12).rgb, 1.0) * w12.x * w12.y;
	s += vec4(texture(tex, vec2(t3.x, t12.y)).rgb, 1.0) * w3.x * w12.y;
	s += vec4(texture(tex, vec2(t12.x, t3.y)).rgb, 1.0) * w12.x * w3.y;
	return clamp(s.rgb / s.a, 0.0, 1.0);
}

void main()
{
	vec2 k = pc.src.xy / pc.dst.xy;
	float most = max(k.x, k.y);
	vec3 c = vec3(0.0);
	if (most > 1.0) { // desenhado maior que a tela: média de tudo o que cai em cada pixel
		int n = clamp(int(ceil(most)), 2, 6);
		for (int y = 0; y < n; y++)
			for (int x = 0; x < n; x++) c += texture(tex, uv + ((vec2(x, y) + 0.5) / float(n) - 0.5) / pc.dst.xy).rgb;
		c /= float(n * n);
	} else if (pc.src.z > 0.5) c = texelFetch(tex, ivec2(min(uv * pc.src.xy, pc.src.xy - 1.0)), 0).rgb;
	else c = bicubic(uv);
	result = vec4(c, 1.0);
}
