// Som: efeitos e vozes do jogo do jogador e a trilha em MP3.
#pragma once
#include "data/vfs.h"

constexpr const char *kThemeSong = "WBC3_Theme.mp3"; // abertura, vitória e derrota

class Audio {
public:
	Audio();
	~Audio();
	bool init(const Vfs &vfs);
	void shutdown();
	void volumes(float effects, float voices, float music);
	/// Toca um .wav do jogo. pan: -1 esquerda, 1 direita. channel 0 = mistura livre; outros números se interrompem.
	bool play(const std::string &name, float volume = 1, float pan = 0, int channel = 0);
	bool has(const std::string &name) const;
	double seconds(const std::string &name); // quanto dura; 0 = não existe
	/// Lista de músicas em ordem aleatória, sem parar. Devolve quantas existem na cópia do jogador.
	size_t playlist(std::vector<std::string> names);
	/// Uma música só, em laço.
	void once(const std::string &music);
	void stopMusic();
	void pause(bool on);

private:
	struct Impl;
	std::unique_ptr<Impl> d;
};
