#include "data/vfs.h"

#include "data/pack.h"

#include <filesystem>
namespace fs = std::filesystem;

namespace {
constexpr u32 kHeader = 28, kRecord = 532;

/// A cifra dos XCR: cada valor novo de um gerador de 16 bits é a cifra do próximo byte em claro.
void buildCipher(u8 decode[256])
{
	bool seen[256] {};
	u32 state = 0x2D8;
	for (int plain = 0; plain < 256;) {
		state = (state * 0x6255 + 0x3619) & 0xFFFF;
		u32 value = std::min<u32>(255, (state << 8) / 65535);
		if (seen[value]) continue;
		seen[value] = true;
		decode[value] = u8(plain++);
	}
}

/// Ordem de prioridade: o que vem depois substitui o que veio antes (o patch 1.03 é o último).
int priority(const std::string &p)
{
	std::string u = upper(p);
	if (u.find("PATCH") != std::string::npos) return 2;
	return 0;
}
} // namespace

bool Vfs::addArchive(const std::string &path)
{
	FILE *f = fopen(path.c_str(), "rb");
	if (!f) return false;
	u8 head[kHeader];
	bool ok = fread(head, 1, kHeader, f) == kHeader && !memcmp(head, "xcr File ", 9);
	if (ok) {
		u32 count = rd32(head + 20), total = rd32(head + 24);
		Bytes table(size_t(count) * kRecord);
		ok = count < 100000 && fread(table.data(), 1, table.size(), f) == table.size();
		int id = int(archives_.size());
		for (u32 i = 0; ok && i < count; i++) {
			const u8 *r = &table[size_t(i) * kRecord];
			std::string name(reinterpret_cast<const char *>(r), strnlen(reinterpret_cast<const char *>(r), 256));
			size_t slash = name.find_last_of("\\/");
			if (slash != std::string::npos) name = name.substr(slash + 1);
			Entry e { id, rd32(r + 512), rd32(r + 516), (rd32(r + 528) & 1) != 0, {} };
			if (u64(e.offset) + e.size > total) continue;
			files_[upper(name)] = e;
		}
		if (ok) archives_.push_back(path);
	}
	fclose(f);
	return ok;
}

bool Vfs::open(const std::string &root)
{
	buildCipher(decode_);
	root_ = root;
	files_.clear();
	archives_.clear();
	extra_.clear();
	std::error_code ec;
	std::vector<std::string> xcr, loose;
	for (fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end; it != end; it.increment(ec)) {
		if (ec) break;
		if (!it->is_regular_file(ec)) continue;
		std::string p = it->path().generic_string();
		(lower(it->path().extension().string()) == ".xcr" ? xcr : loose).push_back(p);
	}
	std::sort(xcr.begin(), xcr.end());
	std::stable_sort(xcr.begin(), xcr.end(), [](auto &a, auto &b) { return priority(a) < priority(b); });
	for (auto &p : xcr)
		if (!addArchive(p)) logf("XCR ilegivel: %s", p.c_str());
	// Nomes repetidos em pastas diferentes: vale sempre o último em ordem alfabética, e não o que o sistema listar por último.
	std::sort(loose.begin(), loose.end(), [](auto &a, auto &b) { return std::pair(lower(a), a) < std::pair(lower(b), b); });
	for (auto &p : loose) files_[upper(fs::path(p).filename().string())] = Entry { -1, 0, 0, false, p };
	for (const char *need : { "ARMY.CFG", "BUILDING.CFG", "HELP.CFG", "AHKX.RLE", "AHKX.ARM", "BKK0.BUI" })
		if (!has(need)) {
			error = std::string("falta ") + need + " em " + root;
			return false;
		}
	if (const char *pack = addOwnFiles(*this)) {
		error = std::string("falta ") + pack + " ao lado do motor: reinstale o Etheria";
		return false;
	}
	return true;
}

void Vfs::addBuiltin(const std::string &name, const u8 *data, size_t size)
{
	files_.emplace(upper(name), Entry { -1, 0, u32(size), false, {}, data });
}

void Vfs::addMod(const std::string &dir)
{
	std::error_code ec;
	std::vector<std::string> all;
	for (fs::recursive_directory_iterator it(dir, fs::directory_options::skip_permission_denied, ec), end; it != end; it.increment(ec)) {
		if (ec) break;
		if (it->is_regular_file(ec)) all.push_back(it->path().generic_string());
	}
	std::sort(all.begin(), all.end());
	for (auto &p : all) {
		fs::path f(p);
		std::string name = upper(f.filename().string());
		if (lower(f.extension().string()) == ".cfg" && has(name)) extra_.insert({ name, p });
		else files_[name] = Entry { -1, 0, 0, false, p };
	}
}

std::string Vfs::modText(const std::string &name) const
{
	std::string out;
	auto [a, b] = extra_.equal_range(upper(name));
	for (; a != b; ++a) {
		Bytes t = readFile(a->second);
		out.append(reinterpret_cast<const char *>(t.data()), t.size()).append("\n");
	}
	return out;
}

Bytes Vfs::read(const std::string &name) const
{
	auto it = files_.find(upper(name));
	if (it == files_.end()) return {};
	const Entry &e = it->second;
	if (e.mem) return Bytes(e.mem, e.mem + e.size);
	if (e.archive < 0) return readFile(e.path);
	Bytes b(e.size);
	FILE *f = fopen(archives_[size_t(e.archive)].c_str(), "rb");
	if (!f) return {};
	fseek(f, long(e.offset), SEEK_SET);
	size_t got = fread(b.data(), 1, b.size(), f);
	fclose(f);
	if (got != b.size()) return {};
	if (e.cipher)
		for (u8 &c : b) c = decode_[c];
	return b;
}

std::string Vfs::text(const std::string &name) const
{
	Bytes b = read(name);
	return { reinterpret_cast<const char *>(b.data()), b.size() };
}

std::vector<std::string> Vfs::withSuffix(const std::string &suffix) const
{
	std::vector<std::string> out;
	std::string s = upper(suffix);
	for (auto &[n, e] : files_)
		if (n.size() > s.size() && n.compare(n.size() - s.size(), s.size(), s) == 0) out.push_back(n);
	std::sort(out.begin(), out.end());
	return out;
}
