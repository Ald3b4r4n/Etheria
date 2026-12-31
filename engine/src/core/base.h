// Tipos e utilidades básicas do motor.
#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

using u8 = uint8_t;
using i8 = int8_t;
using u16 = uint16_t;
using i16 = int16_t;
using u32 = uint32_t;
using i32 = int32_t;
using u64 = uint64_t;
using i64 = int64_t;
using Bytes = std::vector<u8>;

constexpr int kCellW = 32, kCellH = 24;   // uma célula do mapa, em pixels
constexpr int kTileW = 320, kTileH = 240; // um quadrante de terreno (10x10 células)

/// Código de 4 letras dos arquivos do jogo ("AHKX", "BKK0"), sempre em maiúsculas.
struct Code {
	u32 v = 0;
	constexpr Code() = default;
	constexpr Code(std::string_view s)
	{
		for (int i = 0; i < 4; i++) {
			char c = i < int(s.size()) ? s[i] : ' ';
			if (c >= 'a' && c <= 'z') c = char(c - 32);
			v |= u32(u8(c)) << (8 * i);
		}
	}
	constexpr Code(const char *s) : Code(std::string_view(s)) {}
	constexpr char operator[](int i) const { return char(v >> (8 * i)); }
	std::string str() const { return { (*this)[0], (*this)[1], (*this)[2], (*this)[3] }; }
	constexpr explicit operator bool() const { return v != 0 && v != 0x2D2D2D2D; }
	constexpr bool operator==(const Code &) const = default;
	constexpr bool operator<(const Code &o) const { return v < o.v; }
};
template <> struct std::hash<Code> {
	size_t operator()(Code c) const noexcept { return c.v * 2654435761u; }
};

/// Gerador determinístico (xorshift32): a simulação só sorteia por aqui.
struct Rng {
	u32 s = 0x9E3779B9;
	void seed(u32 v) { s = v ? v : 0x9E3779B9; }
	u32 next()
	{
		s ^= s << 13;
		s ^= s >> 17;
		s ^= s << 5;
		return s;
	}
	/// Inteiro em [lo, hi].
	int range(int lo, int hi) { return hi <= lo ? lo : lo + int(next() % u32(hi - lo + 1)); }
	bool chance(int percent) { return range(1, 100) <= percent; }
};

/// Soma de conferência de 64 bits (FNV-1a): a mesma em qualquer aparelho.
struct Mark {
	u64 v = 14695981039346656037ull;
	void byte(u8 b) { v = (v ^ b) * 1099511628211ull; }
	void operator()(i64 n)
	{
		for (int i = 0; i < 8; i++) byte(u8(u64(n) >> (8 * i)));
	}
	void operator()(std::string_view s)
	{
		(*this)(i64(s.size()));
		for (char c : s) byte(u8(c));
	}
};

inline u16 rd16(const u8 *p) { return u16(p[0] | p[1] << 8); }
inline i16 rds16(const u8 *p) { return i16(rd16(p)); }
inline u32 rd32(const u8 *p) { return p[0] | p[1] << 8 | p[2] << 16 | u32(p[3]) << 24; }

inline std::string upper(std::string s)
{
	for (char &c : s) c = char(toupper(u8(c)));
	return s;
}
inline std::string lower(std::string s)
{
	for (char &c : s) c = char(tolower(u8(c)));
	return s;
}
std::string trim(std::string_view s);
std::vector<std::string> split(std::string_view s, std::string_view seps = " \t");
std::string fmt(const char *f, ...);
/// Os textos do jogo são Windows-1252; o motor trabalha em UTF-8.
std::string latin1ToUtf8(std::string_view s);
std::string utf8ToLatin1(std::string_view s); // o que não existe em Latin-1 vira "?"

Bytes readFile(const std::string &path);
bool writeFile(const std::string &path, const void *data, size_t size);
/// Além da saída padrão, grava o registro neste arquivo (recomeçado a cada partida).
void logTo(const std::string &path);
void logf(const char *f, ...);

/// Arquivo "chave=valor" simples (opções e configuração da partida).
struct Ini {
	std::map<std::string, std::string> kv;
	bool load(const std::string &path);
	bool save(const std::string &path) const;
	std::string str(const std::string &k, const std::string &d = "") const;
	int num(const std::string &k, int d = 0) const;
	float real(const std::string &k, float d = 0) const;
	void set(const std::string &k, const std::string &v) { kv[k] = v; }
	void set(const std::string &k, int v) { kv[k] = std::to_string(v); }
	void setReal(const std::string &k, float v) { kv[k] = fmt("%.3f", v); }
};
