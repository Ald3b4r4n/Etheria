#include "hal/audio.h"

#include <SDL.h>
#include <cmath>
#include <deque>
#include <mutex>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#define MINIMP3_IMPLEMENTATION
#define MINIMP3_NO_STDIO
#include "minimp3/minimp3.h"
#include "minimp3/minimp3_ex.h"
#pragma GCC diagnostic pop

namespace {
constexpr int kRate = 48000, kVoices = 28;
// As trilhas do jogo são graves e baixas, e o alto-falante do celular quase não reproduz graves.
#ifdef __ANDROID__
constexpr float kMusicBoost = 1.8f;
#else
constexpr float kMusicBoost = 1.f;
#endif
using Pcm = std::shared_ptr<std::vector<float>>; // mono
} // namespace

struct Audio::Impl {
	const Vfs *vfs = nullptr;
	SDL_AudioDeviceID dev = 0;
	std::mutex lock;
	struct Voice {
		Pcm pcm;
		size_t at = 0;
		float l = 0, r = 0;
		int channel = 0;
		bool speech = false;
	};
	std::vector<Voice> voices;
	std::unordered_map<std::string, Pcm> cache;
	std::deque<std::string> recent;
	size_t cached = 0;
	std::unordered_map<std::string, u32> last;
	float effects = 0.8f, speech = 0.9f, music = 0.5f;
	double loud = 0; // energia média do trecho, para levantar as passagens baixas
	float lift = 1;
	float level = 0; // volume da música agora: vai até `music` aos poucos

	// Música
	std::vector<std::string> list;
	size_t next = 0;
	bool loop = true;
	Bytes song;
	mp3dec_ex_t dec {};
	bool open = false;
	std::vector<i16> buf;
	double pos = 0;
	std::vector<float> ring;
	size_t ringAt = 0;
	u32 seed = 12345;

	void closeSong()
	{
		if (open) mp3dec_ex_close(&dec);
		open = false;
	}
	bool openSong()
	{
		closeSong();
		if (list.empty()) return false;
		if (next >= list.size()) {
			if (!loop) return false;
			next = 0;
		}
		const std::string name = list[next++];
		song = vfs->read(name);
		loud = 0;
		open = !song.empty() && mp3dec_ex_open_buf(&dec, song.data(), song.size(), MP3D_SEEK_TO_SAMPLE) == 0;
		if (!open) logf("musica ilegivel: %s", name.c_str()), list.erase(list.begin() + long(--next));
		return open;
	}
	/// Decodifica mais um pedaço e reamostra para a taxa de saída.
	void refill()
	{
		ring.erase(ring.begin(), ring.begin() + long(ringAt));
		ringAt = 0;
		while (ring.size() < 8192 * 2) {
			if (!open && !openSong()) return;
			buf.resize(4096 * size_t(std::max(1, dec.info.channels)));
			size_t got = mp3dec_ex_read(&dec, buf.data(), buf.size());
			int ch = std::max(1, dec.info.channels);
			if (!got) {
				closeSong();
				if (!openSong()) return;
				continue;
			}
			double step = double(dec.info.hz) / kRate;
			size_t frames = got / size_t(ch);
			double sum = 0;
			for (size_t i = 0; i < got; i++) sum += double(buf[i]) * buf[i];
			sum /= double(got) * 1073741824.0;
			loud = loud > 0 ? loud + (sum - loud) * 0.04 : sum; // perto de 2 segundos
			const float want = std::clamp(0.18f / float(std::sqrt(loud) + 1e-6), 1.f, 2.8f), was = lift;
			lift += (want - lift) * 0.1f;
			for (; pos < double(frames); pos += step) {
				size_t i = size_t(pos), j = std::min(i + 1, frames - 1);
				float f = float(pos - double(i)), up = (was + (lift - was) * float(i) / float(frames)) / 32768.f;
				for (int c = 0; c < 2; c++) {
					size_t k = size_t(c % ch);
					ring.push_back((float(buf[i * size_t(ch) + k]) * (1 - f) + float(buf[j * size_t(ch) + k]) * f) * up);
				}
			}
			pos -= double(frames);
		}
	}

	void mix(float *out, int frames)
	{
		std::lock_guard g(lock);
		std::fill(out, out + frames * 2, 0.f);
		if (!list.empty()) {
			if (ring.size() - ringAt < size_t(frames) * 2) refill();
			size_t n = std::min(size_t(frames) * 2, ring.size() - ringAt);
			constexpr float kStep = 1.f / (kRate * 0.6f);
			for (size_t i = 0; i < n; i++) {
				if (i % 2 == 0) level += std::clamp(music - level, -kStep, kStep);
				out[i] += ring[ringAt + i] * level;
			}
			ringAt += n;
		}
		for (size_t v = 0; v < voices.size();) {
			Voice &x = voices[v];
			float g = x.speech ? speech : effects;
			size_t n = std::min(size_t(frames), x.pcm->size() - x.at);
			for (size_t i = 0; i < n; i++) {
				float s = (*x.pcm)[x.at + i] * g;
				out[i * 2] += s * x.l;
				out[i * 2 + 1] += s * x.r;
			}
			x.at += n;
			if (x.at >= x.pcm->size()) voices.erase(voices.begin() + long(v));
			else v++;
		}
		for (int i = 0; i < frames * 2; i++) { // limitador suave
			float s = out[i];
			out[i] = s > 0.9f ? 0.9f + 0.1f * (1 - 1 / (1 + (s - 0.9f) * 10)) : s < -0.9f ? -0.9f - 0.1f * (1 - 1 / (1 + (-s - 0.9f) * 10)) : s;
		}
	}

	Pcm load(const std::string &name)
	{
		auto it = cache.find(name);
		if (it != cache.end()) return it->second;
		Pcm out;
		Bytes b = vfs->read(name);
		SDL_AudioSpec sp;
		Uint8 *raw = nullptr;
		Uint32 len = 0;
		if (!b.empty() && SDL_LoadWAV_RW(SDL_RWFromConstMem(b.data(), int(b.size())), 1, &sp, &raw, &len)) {
			SDL_AudioCVT cvt;
			if (SDL_BuildAudioCVT(&cvt, sp.format, sp.channels, sp.freq, AUDIO_F32SYS, 1, kRate) >= 0) {
				std::vector<u8> tmp(size_t(len) * size_t(std::max(1, cvt.len_mult)) + 16);
				memcpy(tmp.data(), raw, len);
				cvt.buf = tmp.data();
				cvt.len = int(len);
				size_t bytes = len;
				if (cvt.needed) SDL_ConvertAudio(&cvt), bytes = size_t(cvt.len_cvt);
				const float *f = reinterpret_cast<const float *>(tmp.data());
				out = std::make_shared<std::vector<float>>(f, f + bytes / 4);
			}
			SDL_FreeWAV(raw);
		}
		cache[name] = out;
		recent.push_back(name);
		cached += out ? out->size() * 4 : 0;
		while (cached > (48u << 20) && recent.size() > 1) {
			auto old = cache.find(recent.front());
			if (old != cache.end()) {
				cached -= old->second ? old->second->size() * 4 : 0;
				cache.erase(old);
			}
			recent.pop_front();
		}
		return out;
	}
};

Audio::Audio() = default;
Audio::~Audio() { shutdown(); }

bool Audio::init(const Vfs &vfs)
{
	d = std::make_unique<Impl>();
	d->vfs = &vfs;
	if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) return logf("som: %s", SDL_GetError()), false;
	SDL_AudioSpec want {};
	want.freq = kRate;
	want.format = AUDIO_F32SYS;
	want.channels = 2;
	want.samples = 1024;
	want.userdata = d.get();
	want.callback = [](void *u, Uint8 *s, int len) { static_cast<Impl *>(u)->mix(reinterpret_cast<float *>(s), len / 8); };
	SDL_AudioSpec have;
	d->dev = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
	if (!d->dev) return logf("som: %s", SDL_GetError()), false;
	logf("som: %s, %d Hz", SDL_GetCurrentAudioDriver(), have.freq);
	SDL_PauseAudioDevice(d->dev, 0);
	return true;
}

void Audio::shutdown()
{
	if (!d) return;
	if (d->dev) SDL_CloseAudioDevice(d->dev);
	d->closeSong();
	d.reset();
}

void Audio::volumes(float effects, float voices, float music)
{
	if (!d) return;
	std::lock_guard g(d->lock);
	d->effects = effects, d->speech = voices, d->music = music * kMusicBoost;
}

bool Audio::has(const std::string &name) const { return d && d->vfs->has(name); }

bool Audio::play(const std::string &name, float volume, float pan, int channel)
{
	if (!d || !d->dev || !d->vfs->has(name)) return false;
	std::string key = upper(name);
	u32 now = SDL_GetTicks();
	// O mesmo som várias vezes no mesmo instante vira só barulho.
	if (auto it = d->last.find(key); it != d->last.end() && now - it->second < 70) return true;
	d->last[key] = now;
	std::lock_guard g(d->lock);
	Pcm p = d->load(key);
	if (!p || p->empty()) return false;
	// Um som comprido empilhado sobre si mesmo vira um tambor e toma a vez dos outros.
	const auto same = std::count_if(d->voices.begin(), d->voices.end(), [&](const Impl::Voice &v) { return v.pcm == p; });
	if (!channel && same >= (p->size() > size_t(kRate) * 3 ? 2 : 8)) return true;
	if (channel) std::erase_if(d->voices, [&](const Impl::Voice &v) { return v.channel == channel; });
	if (d->voices.size() >= kVoices) d->voices.erase(d->voices.begin());
	Impl::Voice v;
	v.pcm = p;
	v.l = volume * std::min(1.f, 1 - pan), v.r = volume * std::min(1.f, 1 + pan);
	v.channel = channel;
	v.speech = channel != 0;
	d->voices.push_back(v);
	return true;
}

double Audio::seconds(const std::string &name)
{
	if (!d || !d->dev || !d->vfs->has(name)) return 0;
	std::lock_guard g(d->lock);
	const Pcm p = d->load(upper(name));
	return p ? double(p->size()) / kRate : 0;
}

size_t Audio::playlist(std::vector<std::string> names)
{
	if (!d) return names.size(); // sem som nenhum: não há do que avisar
	std::erase_if(names, [&](const std::string &n) { return !d->vfs->has(n); });
	d->seed = SDL_GetTicks() * 7919 + 13;
	for (size_t i = names.size(); i > 1; i--) {
		d->seed = d->seed * 1103515245 + 12345;
		std::swap(names[i - 1], names[(d->seed >> 8) % i]);
	}
	std::lock_guard g(d->lock);
	d->list = std::move(names), d->next = 0, d->loop = true;
	d->closeSong(), d->ring.clear(), d->ringAt = 0, d->pos = 0;
	return d->list.size();
}

void Audio::once(const std::string &music)
{
	if (!d) return;
	std::lock_guard g(d->lock);
	d->list = { music }, d->next = 0, d->loop = true;
	d->closeSong(), d->ring.clear(), d->ringAt = 0, d->pos = 0;
}

void Audio::stopMusic()
{
	if (!d) return;
	std::lock_guard g(d->lock);
	d->list.clear();
	d->closeSong(), d->ring.clear(), d->ringAt = 0;
}

void Audio::pause(bool on)
{
	if (d && d->dev) SDL_PauseAudioDevice(d->dev, on);
}
