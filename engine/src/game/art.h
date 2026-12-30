// Sprites do jogo na placa de vídeo: folhas aparadas quadro a quadro, com paletas por time.
#pragma once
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
	/// Desenha um quadro com o canto do quadro original em (x, y).
	void draw(const SpriteSheet &s, int col, int row, float x, float y, int team, Color c = {}, int mode = 2, int state = 0, bool turned = false);
	/// Retrato de unidade ou prédio, ampliado com suavização.
	bool portrait(Code c, float x, float y, float size, int team, Color tint = {});
	/// Imagem BMP/PNG inteira.
	struct Pic {
		TexId tex = 0;
		int w = 0, h = 0;
	};
	Pic picture(const std::string &name, bool lasting = true, bool key = true);
	/// Ouro, metal, cristal e pedra.
	TexId resourceIcon(int res);
	const Vfs &vfs;

private:
	struct Job {
		std::string name;
		int fw, fh;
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
