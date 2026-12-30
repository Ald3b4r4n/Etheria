#version 450
// Reduz e borra as partes claras, para o brilho das magias e do fogo.
layout(push_constant) uniform Push { vec4 src; vec4 dir; } pc; // dir.xy: passo; dir.z: 1 = separa as partes claras
layout(set = 0, binding = 0) uniform sampler2D tex;
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 result;
void main()
{
	vec2 step_ = pc.dir.xy / pc.src.xy;
	vec3 sum = vec3(0.0);
	float w[5] = float[](0.227, 0.194, 0.121, 0.054, 0.016);
	for (int i = -4; i <= 4; i++) {
		vec3 c = texture(tex, uv + step_ * float(i)).rgb;
		if (pc.dir.z > 0.5) {
			float m = max(c.r, max(c.g, c.b));
			c *= smoothstep(0.72, 1.0, m);
		}
		sum += c * w[abs(i)];
	}
	result = vec4(sum, 1.0);
}
