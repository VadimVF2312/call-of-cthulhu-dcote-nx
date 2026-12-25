#pragma once
// The part of Winsock xdk/xnet.cpp runs system link on, over BSD sockets (Linux, libnx). The guest sees Winsock's
// error numbers, so WSAGetLastError turns errno into them.
#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <chrono>
#include <cstdint>
#include <thread>

#include <windows.h>

using SOCKET = int;
using u_long = unsigned long;
constexpr SOCKET INVALID_SOCKET = -1;
constexpr int SOCKET_ERROR = -1;

// Winsock's error numbers, which the guest also uses
enum : int {
    WSA_IO_PENDING = 997,
    WSA_IO_INCOMPLETE = 996,
    WSA_OPERATION_ABORTED = 995,
    WSAEINVAL = 10022,
    WSAEWOULDBLOCK = 10035,
    WSAENOTSOCK = 10038,
    WSAESOCKTNOSUPPORT = 10044,
    WSAEAFNOSUPPORT = 10047,
    WSAECONNRESET = 10054,
    WSAETIMEDOUT = 10060,
    WSANOTINITIALISED = 10093,
    WSAHOST_NOT_FOUND = 11001,
};

struct WSADATA {
    WORD wVersion;
};
inline WORD MAKEWORD(int lo, int hi) { return WORD(uint8_t(lo) | uint8_t(hi) << 8); }
inline int WSAStartup(WORD, WSADATA*) { return 0; }

inline int WSAGetLastError() {
    switch (errno) {
        case EAGAIN:
#if EWOULDBLOCK != EAGAIN
        case EWOULDBLOCK:
#endif
        case EINPROGRESS: return WSAEWOULDBLOCK;
        case ECONNRESET:
        case ECONNREFUSED: return WSAECONNRESET;
        case ETIMEDOUT: return WSAETIMEDOUT;
        case EBADF:
        case ENOTSOCK: return WSAENOTSOCK;
        case EAFNOSUPPORT: return WSAEAFNOSUPPORT;
        default: return WSAEINVAL;
    }
}

inline int closesocket(SOCKET s) { return close(s); }
inline int ioctlsocket(SOCKET s, long cmd, u_long* arg) {
    if (cmd != long(FIONBIO)) return -1;
    int flags = fcntl(s, F_GETFL, 0);
    return fcntl(s, F_SETFL, *arg ? flags | O_NONBLOCK : flags & ~O_NONBLOCK);
}
// SIO_UDP_CONNRESET: BSD sockets never fail a receive over an earlier send's port unreachable
inline int WSAIoctl(SOCKET, DWORD, void*, DWORD, void*, DWORD, DWORD*, void*, void*) { return 0; }

// Winsock's lengths are plain ints
inline int getsockname(SOCKET s, sockaddr* a, int* len) { return ::getsockname(s, a, reinterpret_cast<socklen_t*>(len)); }
inline int getpeername(SOCKET s, sockaddr* a, int* len) { return ::getpeername(s, a, reinterpret_cast<socklen_t*>(len)); }
inline SOCKET accept(SOCKET s, sockaddr* a, int* len) { return ::accept(s, a, reinterpret_cast<socklen_t*>(len)); }
inline int recvfrom(SOCKET s, char* b, int n, int flags, sockaddr* a, int* len) {
    return int(::recvfrom(s, b, size_t(n), flags, a, reinterpret_cast<socklen_t*>(len)));
}
inline int getsockopt(SOCKET s, int level, int opt, char* v, int* len) {
    return ::getsockopt(s, level, opt, static_cast<void*>(v), reinterpret_cast<socklen_t*>(len));
}
