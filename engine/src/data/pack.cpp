#include "data/pack.h"

#include "data/vfs.h"
#include "hal/embed.h"
#include "stb/stb_image.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
EMBED(etheria_pack, PACK_DIR "/heroes.pack")
EMBED(etheria_files, PACK_DIR "/files.pack")
#endif

namespace {
struct Blob {
	const u8 *data = nullptr;
	size_t size = 0;
	bool is(const char *mark) const { return size >= 8 && !memcmp(data, mark, 4); }
};

#ifdef _WIN32
/// No Windows a arte fica ao lado do programa, e não dentro dele: 54 MB comprimidos num .exe de 4 parecem um vírus
/// empacotado para os antivírus. O arquivo fica mapeado até o fim do processo.
Blob beside(const wchar_t *name)
{
	std::wstring path(32768, 0);
	path.resize(GetModuleFileNameW(nullptr, path.data(), DWORD(path.size())));
	path.resize(path.find_last_of(L"\\/") + 1);
	Blob b;
	HANDLE file = CreateFileW((path + name).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (file == INVALID_HANDLE_VALUE) return b;
	LARGE_INTEGER size {};
	if (GetFileSizeEx(file, &size) && size.QuadPart > 0)
		if (HANDLE map = CreateFileMappingW(file, nullptr, PAGE_READONLY, 0, 0, nullptr)) {
			b.data = static_cast<const u8 *>(MapViewOfFile(map, FILE_MAP_READ, 0, 0, 0));
			if (b.data) b.size = size_t(size.QuadPart);
			CloseHandle(map);
		}
	CloseHandle(file);
	return b;
}
Blob heroesPack() { return beside(L"heroes.pack"); }
Blob filesPack()
{
	static const Blob b = beside(L"files.pack"); // os arquivos apontam para dentro dele
	return b;
}
#else
Blob heroesPack() { return { etheria_pack, size_t(etheria_pack_end - etheria_pack) }; }
Blob filesPack() { return { etheria_files, size_t(etheria_files_end - etheria_files) }; }
#endif

constexpr u8 kTeamRamp = 224; // 16 tons que recebem a cor do time

std::unordered_map<Code, PackArt> readPack()
{
	std::unordered_map<Code, PackArt> all;
	const Blob pack = heroesPack();
	if (!pack.is("ETPK")) return all;
	const u8 *d = pack.data;
	for (u32 i = 0, n = rd32(d + 4); i < n; i++) {
		const u8 *e = d + 8 + i * 16, *p = d + rd32(e + 8);
		PackArt &a = all[Code(std::string_view(reinterpret_cast<const char *>(e), 4))];
		memcpy(&a.scale, p + 4, 4);
		a.pal = p + 8;
		for (u32 k = 0, m = rd32(p + 1032); k < m; k++) {
			const u8 *h = p + 1036 + k * 52;
			PackAnim s;
			s.id = Anim(h[0]);
			auto v = [&](int at) { return int(rds16(h + 4 + at * 2)); };
			s.cols = v(0), s.rows = v(1), s.tw = v(2), s.th = v(3), s.fw = v(4), s.fh = v(5), s.hotX = v(6), s.hotY = v(7);
			s.base.present = true, s.base.frames = v(8), s.base.hotX = v(9), s.base.hotY = v(10), s.base.fw = v(11), s.base.fh = v(12);
			s.base.strike = v(13), s.base.ringX = v(14), s.base.ringY = v(15), s.base.ringW = v(16), s.base.ringH = v(17);
			const u32 jpeg = rd32(h + 40), mask = rd32(h + 44), end = rd32(h + 48);
			s.jpeg = p + jpeg, s.jpegSize = mask - jpeg, s.mask = p + mask, s.maskSize = end - mask;
			s.frames = s.jpeg - size_t(s.cols * s.rows) * 12;
			a.anims.push_back(s);
		}
	}
	return all;
}

const std::unordered_map<Code, PackArt> &packs()
{
	static const std::unordered_map<Code, PackArt> all = readPack();
	return all;
}
} // namespace

const PackAnim *PackArt::find(Anim a) const
{
	for (const PackAnim &s : anims)
		if (s.id == a) return &s;
	return nullptr;
}

const PackArt *packArt(Code c)
{
	auto it = packs().find(c);
	return it == packs().end() ? nullptr : &it->second;
}

bool packAnims(Code c, AnimSet &out)
{
	const PackArt *p = packArt(c);
	if (!p) return false;
	for (const PackAnim &a : p->anims) out[size_t(a.id)] = a.base;
	return true;
}

const char *addOwnFiles(Vfs &vfs)
{
	const Blob pack = filesPack();
	if (!pack.is("ETPF")) return "files.pack";
	if (packs().empty()) return "heroes.pack";
	const u8 *d = pack.data;
	for (u32 i = 0, n = rd32(d + 4); i < n; i++) {
		const u8 *e = d + 8 + i * 32;
		vfs.addBuiltin(std::string(reinterpret_cast<const char *>(e), strnlen(reinterpret_cast<const char *>(e), 24)), d + rd32(e + 24), rd32(e + 28));
	}
	return nullptr;
}

bool decodePack(const PackArt &art, const PackAnim &a, Bytes &out)
{
	int w = 0, h = 0, n = 0;
	const bool icon = a.id == kIcon;
	u8 *px = stbi_load_from_memory(a.jpeg, int(a.jpegSize), &w, &h, &n, icon ? 4 : 3);
	if (!px) return false;
	const bool fits = w == a.tw && h == a.th;
	const size_t count = size_t(w) * size_t(h);
	if (icon && fits) out.assign(px, px + count * 4);
	if (icon || !fits) return stbi_image_free(px), icon && fits;
	const int row = (w + 3) / 4;
	Bytes bits(size_t(row) * size_t(h));
	const bool ok = stbi_zlib_decode_buffer(reinterpret_cast<char *>(bits.data()), int(bits.size()), reinterpret_cast<const char *>(a.mask), int(a.maskSize)) == int(bits.size());
	if (ok) {
		// Cor mais próxima da paleta para cada tom de 15 bits.
		std::vector<u8> nearest(32768);
		for (int c = 0; c < 32768; c++) {
			const int r = (c >> 10) * 255 / 31, g = (c >> 5 & 31) * 255 / 31, b = (c & 31) * 255 / 31;
			int best = 1 << 30;
			for (int i = 0; i < kTeamRamp; i++) {
				const u8 *q = art.pal + i * 4;
				if (!q[3]) continue;
				const int dr = r - q[0], dg = g - q[1], db = b - q[2], dist = dr * dr * 3 + dg * dg * 5 + db * db * 2;
				if (dist < best) best = dist, nearest[size_t(c)] = u8(i);
			}
		}
		out.assign(count, kPixClear);
		for (int y = 0; y < h; y++)
			for (int x = 0; x < w; x++) {
				const size_t at = size_t(y) * size_t(w) + size_t(x);
				const u8 *c = px + at * 3;
				switch (bits[size_t(y * row + x / 4)] >> (x % 4 * 2) & 3) {
				case 1: out[at] = kPixShadow; break;
				case 2: out[at] = nearest[size_t(c[0] >> 3 << 10 | c[1] >> 3 << 5 | c[2] >> 3)]; break;
				case 3: out[at] = u8(kTeamRamp + std::clamp((std::max({ c[0], c[1], c[2] }) - 24 + 7) * 15 / 231, 0, 15)); break;
				}
			}
	}
	stbi_image_free(px);
	return ok;
}
