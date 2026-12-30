// Os textos que vêm da cópia do jogador, no idioma escolhido.
#pragma once
#include <string>
class Rules;

/// A tradução da frase em inglês; sem tradução, volta como veio. A tabela é i18n/gametext.tsv, a mesma do aplicativo.
std::string gameText(const std::string &english);
/// O mesmo para nomes: "MINOTAUR SHAMAN" vira "Minotaur Shaman" em inglês e "Xamã minotauro" em português.
std::string gameName(const std::string &english);
/// Se a tabela conhece a frase (ou todos os pedaços dela).
bool gameTextKnown(const std::string &english);
/// Troca nomes e descrições das regras. Só depois de Rules::load: as pesquisas são entendidas pelo texto em inglês.
void localize(Rules &rules);
