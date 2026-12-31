// O fio até o aplicativo, que cuida da sala. É sempre um endereço deste aparelho: o motor não fala com a internet.
#pragma once
#include "core/base.h"

/// Recados inteiros, um depois do outro: tamanho (4 bytes), tipo (1) e conteúdo.
class Link {
public:
	Link() = default;
	~Link() { close(); }
	Link(const Link &) = delete;
	Link &operator=(const Link &) = delete;
	bool open(int port);
	void close();
	bool alive() const { return socket_ != kNone; }
	void send(u8 type, const Bytes &body);
	void pump(); // manda e recebe o que der, sem esperar
	bool next(u8 &type, Bytes &body);
	bool flushed() const { return sent_ >= out_.size(); }

private:
	static constexpr std::intptr_t kNone = -1;
	static constexpr size_t kMost = 16 << 20; // nenhum recado passa disso
	std::intptr_t socket_ = kNone;
	Bytes in_, out_;
	size_t read_ = 0, sent_ = 0;
};
