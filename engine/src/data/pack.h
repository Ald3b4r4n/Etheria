// Bonecos próprios do Etheria: folhas de quadros em JPEG, com a máscara à parte. No Android vêm dentro do motor, e no
// Windows, em heroes.pack e files.pack, ao lado dele.
#pragma once
#include "data/sprite.h"

class Vfs;

struct PackAnim {
	Anim id = kStand;
	int cols = 0, rows = 0, tw = 0, th = 0; // quadros, direções e tamanho da textura
	int fw = 0, fh = 0, hotX = 0, hotY = 0; // em pixels da folha
	AnimInfo base;                          // as medidas na escala do mapa, como num .ANI
	const u8 *frames = nullptr, *jpeg = nullptr, *mask = nullptr;
	size_t jpegSize = 0, maskSize = 0;
};
struct PackArt {
	float scale = 1; // pixels da folha por pixel do mapa
	const u8 *pal = nullptr;
	std::vector<PackAnim> anims;
	const PackAnim *find(Anim a) const;
};
/// A arte do pacote com esse código, ou nada.
const PackArt *packArt(Code c);
/// As medidas de todas as animações, para as unidades que só existem no pacote.
bool packAnims(Code c, AnimSet &out);

/// Põe no sistema de arquivos a raça que já vem com o Etheria: regras, sons e o que mais ela usar.
/// Devolve o nome do pacote que falta ou está estragado, ou nullptr.
const char *addOwnFiles(Vfs &vfs);

/// Índices prontos para a textura; os retratos (kIcon) saem em RGBA.
bool decodePack(const PackArt &art, const PackAnim &a, Bytes &out);
