// SPDX-FileCopyrightText: 2002-2026 PCSX2 Dev Team
// SPDX-License-Identifier: GPL-3.0+

#include "Recording/NetplayTransport.h"
#include "common/Console.h"
#include <array>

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

namespace Netplay
{

	using Input = std::array<u8, 18>;

	static constexpr u32 MAGIC = 0x3253504D; // "MPS2"
	static constexpr u16 PROTOCOL_VERSION = 1;
	static constexpr u32 MAX_INPUTS_PER_PACKET = 16;

#pragma pack(push, 1)
	struct PacketHeader
	{
		u32 magic;
		u16 version;
		u16 count;
		u32 first_frame;
	};
#pragma pack(pop)

	class UdpTransport : public Transport
	{
	public:
		UdpTransport(u16 bind_port, const std::string& peer_ip, u16 peer_port, std::string* error);
		~UdpTransport() override;

		bool Send(const void* data, size_t size) override;
		bool Receive(std::vector<u8>* out) override;
		bool IsConnected() const override;
		bool HasFailed() const override;
		std::string Describe() const override;

	private:
		bool OpenSocket(u16 bind_port);
		void CloseSocket();

		socket_t m_socket = BAD_SOCKET;
		sockaddr_in m_peer = {};
		bool m_peer_known = false;
		bool m_got_first_packet = false;
		bool m_failed = false;
		std::string m_error;
	};

	std::unique_ptr<Transport> CreateUdpTransport(u16 bind_port, const std::string& peer_ip, u16 peer_port, std::string* error)
	{
		return std::make_unique<UdpTransport>(bind_port, peer_ip, peer_port, error);
	}

	UdpTransport::UdpTransport(u16 bind_port, const std::string& peer_ip, u16 peer_port, std::string* error)
	{
#ifdef _WIN32
		WSADATA wsa;
		if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
		{
			if (error)
				*error = "WSAStartup fallo";
			m_failed = true;
			return;
		}
#endif

		if (!OpenSocket(bind_port))
		{
			if (error)
				*error = "no se pudo abrir el puerto UDP";
			m_failed = true;
			return;
		}

		if (!peer_ip.empty())
		{
			m_peer.sin_family = AF_INET;
			m_peer.sin_port = htons(peer_port);
			if (inet_pton(AF_INET, peer_ip.c_str(), &m_peer.sin_addr) != 1)
			{
				if (error)
					*error = "IP invalida";
				m_failed = true;
				return;
			}
			m_peer_known = true;
		}
	}

	UdpTransport::~UdpTransport()
	{
		CloseSocket();
#ifdef _WIN32
		WSACleanup();
#endif
	}

	bool UdpTransport::OpenSocket(u16 bind_port)
	{
		m_socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
		if (m_socket == BAD_SOCKET)
			return false;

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
		return bind(m_socket, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == 0;
	}

	void UdpTransport::CloseSocket()
	{
		if (m_socket == BAD_SOCKET)
			return;
#ifdef _WIN32
		closesocket(m_socket);
#else
		close(m_socket);
#endif
		m_socket = BAD_SOCKET;
	}

	bool UdpTransport::Send(const void* data, size_t size)
	{
		if (!m_peer_known || m_failed)
			return false;

		int result = sendto(m_socket, reinterpret_cast<const char*>(data), static_cast<int>(size), 0,
			reinterpret_cast<const sockaddr*>(&m_peer), sizeof(m_peer));
		return result >= 0;
	}

	bool UdpTransport::Receive(std::vector<u8>* out)
	{
		if (m_failed)
			return false;

		u8 buf[1500];
		sockaddr_in from = {};
		socklen_t from_len = sizeof(from);
		const int len = static_cast<int>(recvfrom(m_socket, reinterpret_cast<char*>(buf), sizeof(buf), 0,
			reinterpret_cast<sockaddr*>(&from), &from_len));
		if (len <= 0)
			return false;
		if (len < static_cast<int>(sizeof(PacketHeader)))
			return false;

		PacketHeader hdr;
		std::memcpy(&hdr, buf, sizeof(hdr));
		if (hdr.magic != MAGIC)
			return false;
		if (hdr.version != PROTOCOL_VERSION)
		{
			m_failed = true;
			m_error = "el otro PC usa otra version de Multips2";
			return false;
		}
		if (len < static_cast<int>(sizeof(PacketHeader) + hdr.count * sizeof(Input)))
			return false;

		if (!m_peer_known)
		{
			m_peer = from;
			m_peer_known = true;
		}
		if (!m_got_first_packet)
		{
			m_got_first_packet = true;
			Console.WriteLn("Multips2 netplay: conectado");
		}

		out->assign(buf, buf + len);
		return true;
	}

	bool UdpTransport::IsConnected() const
	{
		return m_peer_known;
	}

	bool UdpTransport::HasFailed() const
	{
		return m_failed;
	}

	std::string UdpTransport::Describe() const
	{
		return "directa";
	}

} // namespace Netplay