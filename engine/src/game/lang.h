// Textos do motor em três idiomas. Nomes de unidades e prédios vêm dos arquivos do jogador.
#pragma once
#include <string>
enum class Lang { Pt, En, Es };
extern Lang gLang;
inline const char *tr(const char *pt, const char *en, const char *es) { return gLang == Lang::Pt ? pt : gLang == Lang::En ? en : es; }

/// Nome da raça no idioma atual; as criadas por mods ficam com o nome que têm.
inline std::string raceTitle(char letter, const std::string &name)
{
	switch (letter) {
	case 'H': return tr("Cavaleiros", "Knights", "Caballeros");
	case 'D': return tr("Anões", "Dwarves", "Enanos");
	case 'U': return tr("Mortos-vivos", "Undead", "No muertos");
	case 'B': return tr("Bárbaros", "Barbarians", "Bárbaros");
	case 'M': return tr("Minotauros", "Minotaurs", "Minotauros");
	case 'O': return tr("Orcs", "Orcs", "Orcos");
	case 'E': return tr("Altos Elfos", "High Elves", "Altos Elfos");
	case 'W': return tr("Elfos da Floresta", "Wood Elves", "Elfos del Bosque");
	case 'K': return tr("Elfos Negros", "Dark Elves", "Elfos Oscuros");
	case 'F': return tr("Fadas", "Fey", "Hadas");
	case 'A': return tr("Anões Negros", "Dark Dwarves", "Enanos Oscuros");
	case 'V': return tr("Demônios", "Daemons", "Demonios");
	case 'P': return tr("Império", "The Empire", "El Imperio");
	case 'L': return "Ssrathi";
	case 'R': return tr("Enxame", "The Swarm", "El Enjambre");
	case 'G': return tr("Senhores da Peste", "Plaguelords", "Señores de la Plaga");
	case 'X': return name == "Demon Hunters" ? tr("Caçadores de Demônios", "Demon Hunters", "Cazadores de Demonios") : name;
	default: return name;
	}
}
