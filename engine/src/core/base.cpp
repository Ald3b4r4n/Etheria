#include "core/base.h"

#include <cstdarg>
#include <filesystem>
#ifdef __ANDROID__
#include <android/log.h>
#endif

std::string trim(std::string_view s)
{
	size_t a = 0, b = s.size();
	while (a < b && u8(s[a]) <= ' ') a++;
	while (b > a && u8(s[b - 1]) <= ' ') b--;
	return std::string(s.substr(a, b - a));
}

std::vector<std::string> split(std::string_view s, std::string_view seps)
{
	std::vector<std::string> out;
	size_t i = 0;
	while (i < s.size()) {
		size_t j = s.find_first_of(seps, i);
		if (j == std::string_view::npos) j = s.size();
		if (j > i) out.emplace_back(s.substr(i, j - i));
		i = j + 1;
	}
	return out;
}

std::string fmt(const char *f, ...)
{
	char buf[1024];
	va_list ap;
	va_start(ap, f);
	int n = vsnprintf(buf, sizeof buf, f, ap);
	va_end(ap);
	return std::string(buf, size_t(std::clamp(n, 0, int(sizeof buf) - 1)));
}

std::string utf8ToLatin1(std::string_view s)
{
	std::string o;
	for (size_t i = 0; i < s.size(); i++) {
		const u8 c = u8(s[i]);
		if (c < 0x80) o += char(c);
		else if ((c == 0xC2 || c == 0xC3) && i + 1 < s.size()) o += char((c & 3) << 6 | (u8(s[++i]) & 63));
		else if ((c & 0xC0) != 0x80) o += '?';
	}
	return o;
}

std::string latin1ToUtf8(std::string_view s)
{
	std::string o;
	o.reserve(s.size());
	for (char ch : s) {
		u32 c = u8(ch);
		if (c == 0x91 || c == 0x92) c = '\'';
		if (c == 0x93 || c == 0x94) c = '"';
		if (c == 0x96 || c == 0x97) c = '-';
		if (c < 0x80) o += char(c);
		else {
			o += char(0xC0 | c >> 6);
			o += char(0x80 | (c & 63));
		}
	}
	return o;
}

Bytes readFile(const std::string &path)
{
	Bytes b;
	FILE *f = fopen(path.c_str(), "rb");
	if (!f) return b;
	fseek(f, 0, SEEK_END);
	long n = ftell(f);
	fseek(f, 0, SEEK_SET);
	if (n > 0) {
		b.resize(size_t(n));
		if (fread(b.data(), 1, b.size(), f) != b.size()) b.clear();
	}
	fclose(f);
	return b;
}

bool writeFile(const std::string &path, const void *data, size_t size)
{
	std::error_code ec;
	auto parent = std::filesystem::path(path).parent_path();
	if (!parent.empty()) std::filesystem::create_directories(parent, ec);
	// Escreve ao lado e troca: uma queda no meio não estraga o arquivo antigo.
	std::string tmp = path + ".tmp";
	FILE *f = fopen(tmp.c_str(), "wb");
	if (!f) return false;
	bool ok = fwrite(data, 1, size, f) == size;
	ok = fclose(f) == 0 && ok;
	if (!ok) return false;
	std::filesystem::rename(tmp, path, ec);
	return !ec;
}

static std::string logPath;

void logTo(const std::string &path)
{
	logPath = path;
	writeFile(path, "", 0);
}

void logf(const char *f, ...)
{
	va_list ap;
	if (!logPath.empty()) { // registro que o jogador pode copiar no aplicativo
		if (FILE *o = fopen(logPath.c_str(), "ab")) {
			va_start(ap, f);
			vfprintf(o, f, ap);
			fputc('\n', o);
			fclose(o);
			va_end(ap);
		}
	}
	va_start(ap, f);
#ifdef __ANDROID__
	__android_log_vprint(ANDROID_LOG_INFO, "etheria", f, ap);
#else
	vfprintf(stderr, f, ap);
	fputc('\n', stderr);
#endif
	va_end(ap);
}

bool Ini::load(const std::string &path)
{
	Bytes b = readFile(path);
	std::string_view all(reinterpret_cast<const char *>(b.data()), b.size());
	for (auto &line : split(all, "\r\n")) {
		size_t eq = line.find('=');
		if (line[0] == '#' || line[0] == ';' || eq == std::string::npos) continue;
		kv[trim(line.substr(0, eq))] = trim(line.substr(eq + 1));
	}
	return !b.empty();
}

bool Ini::save(const std::string &path) const
{
	std::string s;
	for (auto &[k, v] : kv) s += k + "=" + v + "\n";
	return writeFile(path, s.data(), s.size());
}

std::string Ini::str(const std::string &k, const std::string &d) const
{
	auto it = kv.find(k);
	return it == kv.end() ? d : it->second;
}
int Ini::num(const std::string &k, int d) const
{
	auto it = kv.find(k);
	return it == kv.end() || it->second.empty() ? d : atoi(it->second.c_str());
}
float Ini::real(const std::string &k, float d) const
{
	auto it = kv.find(k);
	return it == kv.end() || it->second.empty() ? d : float(atof(it->second.c_str()));
}
