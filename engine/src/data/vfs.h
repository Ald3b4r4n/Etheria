// Acesso aos arquivos do jogo do próprio jogador: os contêineres .xcr e os arquivos soltos.
// Formato do XCR em docs/FORMATOS.md.
#pragma once
#include "core/base.h"

class Vfs {
public:
	/// Abre a pasta do jogo (a que tem Assets/, English/ e Scenario/).
	bool open(const std::string &root);
	/// Um arquivo que já vem com o programa; o que existir no jogo com o mesmo nome continua valendo.
	void addBuiltin(const std::string &name, const u8 *data, size_t size);
	/// Uma pasta de mod: os arquivos dela valem no lugar dos originais; os .cfg se somam a eles.
	void addMod(const std::string &dir);
	/// Um mapa do jogador: vale pelo nome dado, que começa com "@".
	void addOwn(const std::string &name, const std::string &path) { files_[upper(name)] = Entry { -1, 0, 0, false, path }; }
	/// Lê um arquivo pelo nome, sem pasta e sem diferenciar maiúsculas ("AHKX.RLE").
	Bytes read(const std::string &name) const;
	std::string text(const std::string &name) const;
	/// O texto que os mods acrescentam a um .cfg do jogo.
	std::string modText(const std::string &name) const;
	bool has(const std::string &name) const { return files_.count(upper(name)) != 0; }
	/// Nomes que terminam com o sufixo dado (".SCN").
	std::vector<std::string> withSuffix(const std::string &suffix) const;
	size_t count() const { return files_.size(); }
	const std::string &root() const { return root_; }
	std::string error;

private:
	struct Entry {
		int archive; // -1: arquivo solto
		u32 offset, size;
		bool cipher;
		std::string path;
		const u8 *mem = nullptr;
	};
	bool addArchive(const std::string &path);
	std::string root_;
	std::vector<std::string> archives_;
	std::unordered_map<std::string, Entry> files_;
	std::multimap<std::string, std::string> extra_; // .cfg dos mods
	u8 decode_[256] {};
};
