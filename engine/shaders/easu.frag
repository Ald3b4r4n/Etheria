#version 450
// AMD FidelityFX Super Resolution 1.0: passe de ampliação (EASU). Código da AMD sob licença MIT.
#extension GL_GOOGLE_include_directive : require
layout(push_constant) uniform Push { vec4 src; vec4 dst; } pc; // src: imagem e janela usada; dst: saída e deslocamento
layout(set = 0, binding = 0) uniform sampler2D tex;
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 result;
#define A_GPU 1
#define A_GLSL 1
#include "ffx_a.h"
#define FSR_EASU_F 1
AF4 FsrEasuRF(AF2 p) { return textureGather(tex, p, 0); }
AF4 FsrEasuGF(AF2 p) { return textureGather(tex, p, 1); }
AF4 FsrEasuBF(AF2 p) { return textureGather(tex, p, 2); }
#include "ffx_fsr1.h"
void main()
{
	AU4 c0, c1, c2, c3;
	FsrEasuConOffset(c0, c1, c2, c3, pc.src.z, pc.src.w, pc.src.x, pc.src.y, pc.dst.x, pc.dst.y, pc.dst.z, pc.dst.w);
	AF3 c;
	FsrEasuF(c, AU2(gl_FragCoord.xy), c0, c1, c2, c3);
	result = vec4(c, 1.0);
}
