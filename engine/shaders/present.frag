#version 450
// O mundo pronto, maior que a tela, reduzido ao tamanho dela: média de tudo o que cai em cada pixel.
layout(push_constant) uniform Push {
	vec4 src; // tamanho da imagem
	vec4 dst; // tamanho da tela
} pc;
layout(set = 0, binding = 0) uniform sampler2D tex;
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 result;

void main()
{
	vec2 k = pc.src.xy / pc.dst.xy;
	int n = clamp(int(ceil(max(k.x, k.y))), 2, 6);
	vec3 c = vec3(0.0);
	for (int y = 0; y < n; y++)
		for (int x = 0; x < n; x++) c += texture(tex, uv + ((vec2(x, y) + 0.5) / float(n) - 0.5) / pc.dst.xy).rgb;
	result = vec4(c / float(n * n), 1.0);
}
