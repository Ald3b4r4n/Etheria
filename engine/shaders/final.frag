#version 450
// Último passe do mundo: nitidez (RCAS, da AMD), filtro escolhido, brilho, cor e efeitos de tela.
#extension GL_GOOGLE_include_directive : require
layout(push_constant) uniform Push {
	vec4 src;    // tamanho da entrada; z = filtro (+8 com a camada de detalhe); w = nitidez
	vec4 dst;    // tamanho da tela; z = brilho das luzes; w = tempo
	vec4 grade;  // vibração, contraste, gama, luminosidade
	vec4 extra;  // linhas de CRT, vinheta, contra faixas, tom quente
	vec4 part;   // que parte da imagem do mundo aparece: início e tamanho
} pc;
layout(set = 0, binding = 0) uniform sampler2D tex;
layout(set = 1, binding = 0) uniform sampler2D glow;
layout(set = 2, binding = 0) uniform sampler2D detail;
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 result;
#define A_GPU 1
#define A_GLSL 1
#include "ffx_a.h"
#define FSR_RCAS_F 1
AF4 FsrRcasLoadF(ASU2 p) { return texelFetch(tex, clamp(p, ASU2(0), ASU2(pc.src.xy) - 1), 0); }
void FsrRcasInputF(inout AF1 r, inout AF1 g, inout AF1 b) {}
#include "ffx_fsr1.h"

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

vec3 sharpBilinear(vec2 at)
{
	vec2 p = at * pc.src.xy, scale = max(vec2(1.0), pc.dst.xy / pc.src.xy);
	vec2 b = floor(p) + 0.5, d = p - b, edge = 0.5 - 0.5 / scale;
	vec2 f = (d - clamp(d, -edge, edge)) * scale;
	return texture(tex, (b + f) / pc.src.xy).rgb;
}

void main()
{
	vec3 c;
	vec2 at = pc.part.xy + uv * pc.part.zw;
	int kind = int(pc.src.z + 0.5) & 7;
	if (kind == 0) { // já no tamanho da tela (FSR): só a nitidez
		if (pc.src.w > 0.0) {
			AU4 con;
			FsrRcasCon(con, 2.0 * (1.0 - pc.src.w));
			AF1 r, g, b;
			FsrRcasF(r, g, b, AU2(gl_FragCoord.xy), con);
			c = vec3(r, g, b);
		} else c = texelFetch(tex, ivec2(gl_FragCoord.xy), 0).rgb;
	} else if (kind == 1) c = texelFetch(tex, ivec2(min(at * pc.src.xy, pc.src.xy - 1.0)), 0).rgb;
	else if (kind == 2) c = sharpBilinear(at);
	else if (pc.dst.x < pc.src.x * pc.part.z) { // resolução menor que a da arte: média, para não cintilar
		vec2 area = pc.part.zw / pc.dst.xy;
		c = vec3(0.0);
		for (int y = 0; y < 3; y++)
			for (int x = 0; x < 3; x++) c += texture(tex, at + (vec2(x, y) - 1.0) / 3.0 * area).rgb;
		c /= 9.0;
	} else c = bicubic(at);
	if (kind != 0 && pc.src.w > 0.0) {
		vec2 px = 1.0 / pc.src.xy;
		vec3 around = texture(tex, at + vec2(px.x, 0)).rgb + texture(tex, at - vec2(px.x, 0)).rgb + texture(tex, at + vec2(0, px.y)).rgb + texture(tex, at - vec2(0, px.y)).rgb;
		c = clamp(c + (c - around * 0.25) * pc.src.w * 0.6, 0.0, 1.0);
	}
	if (pc.src.z > 7.5) { // bonecos recriados, já na resolução da tela
		vec4 h = texelFetch(detail, ivec2(gl_FragCoord.xy), 0);
		c = c * (1.0 - h.a) + h.rgb;
	}
	if (pc.dst.z > 0.0) c += texture(glow, at).rgb * pc.dst.z * (1.0 - c * c); // o que já é claro (a neve) guarda o desenho
	// A arte é de 16 bits: um ruído de meio nível desfaz as faixas dos degradês.
	if (pc.extra.z > 0.0) {
		float n = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
		c += (n - 0.5) * pc.extra.z / 48.0;
	}
	float l = dot(c, vec3(0.2126, 0.7152, 0.0722)), top = max(c.r, max(c.g, c.b)), low = min(c.r, min(c.g, c.b));
	c = mix(vec3(l), c, 1.0 + pc.grade.x * (1.0 - (top - low)));
	c = (c - 0.5) * pc.grade.y + 0.5 + pc.grade.w;
	c = pow(max(c, 0.0), vec3(1.0 / pc.grade.z));
	c *= mix(vec3(1.0), vec3(1.06, 1.0, 0.9), pc.extra.w);
	if (pc.extra.x > 0.0) {
		float line = 0.5 + 0.5 * cos(uv.y * pc.dst.y * 6.2831853 / max(3.0, pc.dst.y / 540.0));
		c *= 1.0 - pc.extra.x * 0.45 * line;
		c *= 1.0 + pc.extra.x * 0.18;
	}
	vec2 v = uv - 0.5;
	c *= 1.0 - pc.extra.y * dot(v, v) * 1.1;
	result = vec4(clamp(c, 0.0, 1.0), 1.0);
}
