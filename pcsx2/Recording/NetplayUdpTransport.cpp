// SPDX-FileCopyrightText: 2002-2026 PCSX2 Dev Team
// SPDX-License-Identifier: GPL-3.0+

#include "Recording/NetplayTransport.h"

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
using socket_t = SOCKET;
static constexpr socket_t BAD_SOCKET = INVALID_SOCKET;
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
using socket_t = int;
static constexpr socket_t BAD_SOCKET = -1;
#endif

// Plain UDP transport (LAN, Tailscale, open port). It only moves datagrams: validating the
// netplay packet format stays in Netplay.cpp, so other transports (ICE) behave the same.
namespace Netplay
{
	namespace
	{
		class UdpTransport final : public Transport
		{
		public:
			~UdpTransport() override
			{
				if (m_socket != BAD_SOCKET)
				{
#ifdef _WIN32
					closesocket(m_socket);
#else
					close(m_socket);
#endif
				}
#ifdef _WIN32
				if (m_wsa_started)
					WSACleanup();
#endif
			}

			bool Init(u16 bind_port, const std::string& peer_ip, u16 peer_port, std::string* error)
			{
#ifdef _WIN32
				WSADATA wsa;
				if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
				{
					*error = "no se pudo iniciar la red (WSAStartup)";
					return false;
				}
				m_wsa_started = true;
#endif
				if (!peer_ip.empty())
				{
					m_peer.sin_family = AF_INET;
					m_peer.sin_port = htons(peer_port);
					if (inet_pton(AF_INET, peer_ip.c_str(), &m_peer.sin_addr) != 1)
					{
						*error = "IP invalida";
						return false;
					}
					m_peer_known = true;
				}

				m_socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
				if (m_socket == BAD_SOCKET)
				{
					*error = "no se pudo abrir el puerto UDP";
					return false;
				}
#ifdef _WIN32
				u_long nonblocking = 1;
				ioctlsocket(m_socket, FIONBIO, &nonblocking);
#else
				fcntl(m_socket, F_SETFL, fcntl(m_socket, F_GETFL, 0) | O_NONBLOCK);
#endif
				sockaddr_in addr = {};
				addr.sin_family = AF_INET;
				addr.sin_addr.s_addr = htonl(INADDR_ANY);
				addr.sin_port = htons(bind_port);
				if (bind(m_socket, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0)
				{
					*error = "no se pudo abrir el puerto UDP (¿esta en uso?)";
					return false;
				}
				return true;
			}

			bool Send(const void* data, size_t size) override
			{
				// Not knowing the peer yet (host waiting) or a lost datagram is not fatal: lockstep resends.
				if (m_peer_known)
				{
					sendto(m_socket, static_cast<const char*>(data), static_cast<int>(size), 0,
						reinterpret_cast<const sockaddr*>(&m_peer), sizeof(m_peer));
				}
				return true;
			}

			bool Receive(std::vector<u8>* out) override
			{
				u8 buf[1500];
				sockaddr_in from = {};
				socklen_t from_len = sizeof(from);
				const int len = static_cast<int>(recvfrom(m_socket, reinterpret_cast<char*>(buf), sizeof(buf), 0,
					reinterpret_cast<sockaddr*>(&from), &from_len));
				if (len <= 0)
					return false;

				// Host: the first datagram tells us who the guest is (same as fase 2).
				if (!m_peer_known)
				{
					m_peer = from;
					m_peer_known = true;
				}
				out->assign(buf, buf + len);
				return true;
			}

			bool IsConnected() const override { return m_peer_known; }
			bool HasFailed() const override { return false; }
			std::string Describe() const override { return "directa"; }

		private:
			socket_t m_socket = BAD_SOCKET;
			sockaddr_in m_peer = {};
			bool m_peer_known = false;
#ifdef _WIN32
			bool m_wsa_started = false;
#endif
		};
	} // namespace

	std::unique_ptr<Transport> CreateUdpTransport(u16 bind_port, const std::string& peer_ip, u16 peer_port, std::string* error)
	{
		auto t = std::make_unique<UdpTransport>();
		if (!t->Init(bind_port, peer_ip, peer_port, error))
			return nullptr;
		return t;
	}
} // namespace Netplay
