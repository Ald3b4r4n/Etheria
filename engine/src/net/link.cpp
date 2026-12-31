#include "net/link.h"
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace {
#ifdef _WIN32
using Socket = SOCKET;
bool later() { return WSAGetLastError() == WSAEWOULDBLOCK; }
void shut(Socket s) { closesocket(s); }
bool begin()
{
	static const bool ok = [] {
		WSADATA d;
		return WSAStartup(MAKEWORD(2, 2), &d) == 0;
	}();
	return ok;
}
void loose(Socket s)
{
	u_long on = 1;
	ioctlsocket(s, FIONBIO, &on);
}
constexpr int kQuiet = 0;
#else
using Socket = int;
bool later() { return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR; }
void shut(Socket s) { ::close(s); }
bool begin() { return true; }
void loose(Socket s) { fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK); }
constexpr int kQuiet = MSG_NOSIGNAL;
#endif
} // namespace

bool Link::open(int port)
{
	close();
	if (port <= 0 || port > 65535 || !begin()) return false;
	const Socket s = ::socket(AF_INET, SOCK_STREAM, 0);
	if (std::intptr_t(s) == kNone) return false;
	sockaddr_in a {};
	a.sin_family = AF_INET, a.sin_port = htons(u16(port)), a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	if (::connect(s, reinterpret_cast<sockaddr *>(&a), sizeof a) != 0) return shut(s), false;
	int on = 1;
	setsockopt(s, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char *>(&on), sizeof on);
	loose(s);
	socket_ = std::intptr_t(s);
	return true;
}

void Link::close()
{
	if (socket_ != kNone) shut(Socket(socket_));
	socket_ = kNone, in_.clear(), out_.clear(), read_ = sent_ = 0;
}

void Link::send(u8 type, const Bytes &body)
{
	if (!alive()) return;
	const u32 n = u32(body.size() + 1);
	for (int i = 0; i < 4; i++) out_.push_back(u8(n >> (8 * i)));
	out_.push_back(type);
	out_.insert(out_.end(), body.begin(), body.end());
}

void Link::pump()
{
	if (!alive()) return;
	while (sent_ < out_.size()) {
		const auto n = ::send(Socket(socket_), reinterpret_cast<const char *>(&out_[sent_]), int(std::min<size_t>(out_.size() - sent_, 1 << 16)), kQuiet);
		if (n > 0) sent_ += size_t(n);
		else if (n < 0 && later()) break;
		else return close();
	}
	if (flushed()) out_.clear(), sent_ = 0;
	if (read_ > 1 << 16 || read_ == in_.size()) in_.erase(in_.begin(), in_.begin() + long(read_)), read_ = 0;
	char part[1 << 14];
	for (int k = 0; k < 256; k++) {
		const auto n = ::recv(Socket(socket_), part, sizeof part, 0);
		if (n > 0) in_.insert(in_.end(), part, part + n);
		else if (n < 0 && later()) break;
		else {
			shut(Socket(socket_)), socket_ = kNone; // o que já chegou ainda vale
			break;
		}
	}
}

bool Link::next(u8 &type, Bytes &body)
{
	if (in_.size() - read_ < 5) return false;
	const u32 n = rd32(&in_[read_]);
	if (n < 1 || n > kMost) return close(), false;
	if (in_.size() - read_ < 4 + size_t(n)) return false;
	type = in_[read_ + 4];
	body.assign(in_.begin() + long(read_ + 5), in_.begin() + long(read_ + 4 + n));
	read_ += 4 + n;
	return true;
}
