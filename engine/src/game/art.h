// Sprites do jogo na placa de vídeo: folhas aparadas quadro a quadro, com paletas por time.
#pragma once
#include "data/pack.h"
#include "data/rules.h"
#include "gfx/renderer.h"

#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>

constexpr int kTeamColors = 9; // 8 jogadores e o neutro
extern const u32 kTeamRgb[kTeamColors];

struct FrameRect {
	i16 x = 0, y = 0, w = 0, h = 0, ox = 0, oy = 0; // na textura; ox, oy = onde fica dentro do quadro original
};
struct SpriteSheet {
	int cols = 1, rows = 1, fw = 0, fh = 0, tw = 0, th = 0;
	std::vector<FrameRect> frames;
	bool rgba = false, failed = false;
	// Só nas folhas recriadas: quantos pixels por pixel do mapa, e o ponto do chão nela e na original.
	float scale = 0;
	int hotX = 0, hotY = 0, baseX = 0, baseY = 0, baseCols = 1;
	/// O quadro da folha que corresponde ao quadro original.
	int col(float f, bool loop) const { return scale > 0 ? std::min(cols - 1, int(f * float(cols) / float(std::max(1, baseCols))) % (loop ? cols : 1 << 20)) : int(f); }
	TexId tex = 0;
	std::array<TexId, kTeamColors> tinted {}; // só nas folhas PNG de mods
	std::array<std::array<u32, 256>, 3> pal {}; // normal, pedra e gelo
	std::array<std::array<i16, 3>, kTeamColors> row {};
	bool team = false; // tem pixels na cor do time
	Bytes pixels;      // até subir para a placa
};

class Art {
public:
	Art(const Vfs &vfs, Renderer &r);
	~Art();
	/// A folha pronta para desenhar, ou nada enquanto carrega (wait = espera agora).
	const SpriteSheet *sheet(const std::string &name, int fw, int fh, bool wait = false);
	void want(const std::string &name, int fw, int fh) { sheet(name, fw, fh); }
	size_t pending();
	bool remade = true; // heróis recriados no lugar dos originais
	bool faces = true;  // e retratos da história
	/// A pose que existe no boneco recriado no lugar de [a]; sem ela, o herói voltaria à arte original no meio da partida.
	Anim pose(Code c, Anim a) const;
	/// Desenha um quadro com o canto do quadro original em (x, y).
	void draw(const SpriteSheet &s, int col, int row, float x, float y, int team, Color c = {}, int mode = 2, int state = 0, bool turned = false);
	/// Retrato de unidade ou prédio, ampliado com suavização.
	bool portrait(Code c, float x, float y, float size, int team, Color tint = {});
	/// O primeiro quadro da folha, inteiro dentro do espaço dado.
	void small(const SpriteSheet &s, float x, float y, float w, float h, int team, Color tint = {}, size_t frame = 0);
	/// Um baú, fechado ou aberto e vazio, com o pé dele em (x, y) do mapa.
	void chest(float x, float y, bool open, Color tint = {});
	/// O mesmo baú, inteiro dentro do espaço dado.
	void chestIn(float x, float y, float w, float h, bool open, Color tint = {});
	/// O boneco andando, numa grade de 8 passos por 8 direções (norte primeiro, no sentido horário): os pés ficam no
	/// meio da célula, a 85% da altura. Não usa a placa de vídeo.
	static Image strip(const Vfs &vfs, Code c, const AnimSet &anims, bool remade);
	/// Imagem BMP/PNG inteira.
	struct Pic {
		TexId tex = 0;
		int w = 0, h = 0;
	};
	Pic picture(const std::string &name, bool lasting = true, bool key = true);
	/// O retrato de quem fala na história, ou o que o jogador deu ao herói.
	Pic face(int n);
	/// Ouro, metal, cristal e pedra.
	TexId resourceIcon(int res);
	const Vfs &vfs;

private:
	struct Job {
		std::string name;
		int fw, fh;
		const PackArt *art = nullptr;
		const PackAnim *anim = nullptr;
	};
	static std::unique_ptr<SpriteSheet> build(const Vfs &vfs, const Job &j);
	void upload(SpriteSheet &s);
	void work();
	Renderer &r_;
	std::unordered_map<std::string, std::unique_ptr<SpriteSheet>> sheets_;
	std::unordered_map<std::string, bool> asked_;
	std::unordered_map<std::string, Pic> pics_;
	std::array<TexId, 4> res_ {};
	std::deque<Job> jobs_;
	std::vector<std::pair<std::string, std::unique_ptr<SpriteSheet>>> done_;
	std::mutex lock_;
	std::condition_variable wake_;
	bool stop_ = false;
	std::vector<std::thread> threads_;
};
