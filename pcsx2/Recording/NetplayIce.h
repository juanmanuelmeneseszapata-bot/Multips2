// SPDX-FileCopyrightText: 2002-2026 PCSX2 Dev Team
// SPDX-License-Identifier: GPL-3.0+

#pragma once

#include "Recording/NetplayTransport.h"

#include <memory>
#include <string>
#include <vector>

// Multips2: NAT traversal with ICE (libjuice, MPL-2.0). Gathers this PC's addresses
// (local, public via STUN, and relay via TURN if configured), and tries every pair with the
// peer's addresses until one works (UDP hole punching). Non-trickle: the full description is
// exchanged once through the lobby (see NetplayLobby.h).
namespace Netplay
{
	struct IceServer
	{
		std::string host;
		u16 port = 0;
		std::string username; // empty for STUN
		std::string password;
	};

	struct IceConfig
	{
		IceServer stun{"stun.cloudflare.com", 3478, {}, {}};
		std::vector<IceServer> turn; // optional relays, from the lobby
		u16 port_range_begin = 0; // 0 = any port
		u16 port_range_end = 0;
	};

	class IceTransport : public Transport
	{
	public:
		// Creates the agent and starts gathering candidates. Returns nullptr on failure.
		static std::unique_ptr<IceTransport> Create(const IceConfig& config, std::string* error);

		~IceTransport() override = default;

		// True when all local candidates are known (STUN/TURN answered or timed out).
		virtual bool IsGatheringDone() const = 0;

		// Full local description (SDP text with candidates). Call after IsGatheringDone().
		virtual std::string GetLocalDescription() const = 0;

		// Peer description received from the lobby. Starts the connectivity checks.
		virtual bool SetRemoteDescription(const std::string& description, std::string* error) = 0;
	};
} // namespace Netplay
