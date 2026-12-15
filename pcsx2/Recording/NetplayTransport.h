// SPDX-FileCopyrightText: 2002-2026 PCSX2 Dev Team
// SPDX-License-Identifier: GPL-3.0+

#pragma once

#include "common/Pcsx2Defs.h"

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

// Multips2: how netplay packets travel between the two PCs.
// Netplay.cpp only needs "send a datagram" / "get the next datagram", so the lockstep code
// does not care whether the peer is on the LAN, behind a NAT (ICE) or reached through a relay.
namespace Netplay
{
	class Transport
	{
	public:
		virtual ~Transport() = default;

		// Non-blocking. Datagrams may be lost or reordered (same guarantees as UDP).
		// Returns false only on a fatal error.
		virtual bool Send(const void* data, size_t size) = 0;

		// Non-blocking. Moves the next received datagram into *out and returns true, or returns false if none.
		virtual bool Receive(std::vector<u8>* out) = 0;

		// True once packets can flow to the peer.
		virtual bool IsConnected() const = 0;

		// True when the connection can no longer work (ICE failed, socket error...).
		virtual bool HasFailed() const = 0;

		// Short human text for the OSD/log, e.g. "directa (LAN)", "internet P2P", "relé TURN".
		virtual std::string Describe() const = 0;
	};

	// TODO(NEMOTRON-2): move the raw UDP socket code from Netplay.cpp into a class implementing
	// Transport (file NetplayUdpTransport.cpp). host: bind_port and learn the peer from the first packet;
	// join: send to ip:port. Behaviour must stay identical to fase 2 (LAN and Tailscale keep working).
	std::unique_ptr<Transport> CreateUdpTransport(u16 bind_port, const std::string& peer_ip, u16 peer_port, std::string* error);
} // namespace Netplay
