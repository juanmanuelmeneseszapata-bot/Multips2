// SPDX-FileCopyrightText: 2002-2026 PCSX2 Dev Team
// SPDX-License-Identifier: GPL-3.0+

#pragma once

#include "Recording/NetplayIce.h"

#include <memory>
#include <optional>
#include <string>

class HTTPDownloader;

// Multips2: client for the "lobby" (tools/multips2-lobby, a free Cloudflare Worker).
// The lobby only lets the two PCs find each other: it stores each side's ICE description for a
// few minutes under a 6-character room code. Game traffic never goes through it.
//
// Protocol (JSON bodies; HTTPDownloader can only GET and POST, so tokens travel in the body/query):
//   POST {base}/v1/rooms                    {"v":1,"info":{...}}            -> 201 {"code","token","ttl_ms"}
//   POST {base}/v1/rooms/{code}/join        {"v":1,"info":{...}}            -> 200 {"token","host_info"} | 404 | 409 full
//   POST {base}/v1/rooms/{code}/ice-servers {"token"}                       -> 200 {"stun":[{host,port}],"turn":[{host,port,username,credential}]}
//   POST {base}/v1/rooms/{code}/description {"token","description"}         -> 200
//   GET  {base}/v1/rooms/{code}/peer?token=                                 -> 200 {"info","description"} | 204 not yet
//   POST {base}/v1/rooms/{code}/close       {"token"}                       -> 200
namespace Netplay
{
	// What each PC tells the other before connecting, to refuse early with a clear message.
	struct LobbyInfo
	{
		u32 protocol = 1; // must match PROTOCOL_VERSION in Netplay.cpp
		std::string build; // Multips2 build id (git hash), both PCs must match
		std::string serial; // game serial, e.g. "SLES-50877"
		u32 crc = 0; // game CRC
	};

	class LobbyClient
	{
	public:
		explicit LobbyClient(std::string base_url);
		~LobbyClient();

		// Host. On success room_code() is valid (show it with RoomCode::Format()).
		bool CreateRoom(const LobbyInfo& info, std::string* error);

		// Guest. code is what the person typed; it is normalized here.
		bool JoinRoom(const std::string& code, const LobbyInfo& info, std::string* error);

		// STUN/TURN servers to give to IceTransport::Create(). Falls back to public STUN on error.
		IceConfig GetIceConfig();

		bool PublishDescription(const std::string& description, std::string* error);

		// Non-blocking poll. Returns the peer's description once it is there.
		// Call about once per second; *error is set if the room is gone.
		std::optional<std::string> PollPeerDescription(std::string* error);

		// Host only: info sent by the guest (valid after PollPeerDescription() returned a value).
		const LobbyInfo& peer_info() const { return m_peer_info; }

		// Best effort, also called by the destructor.
		void Close();

		const std::string& room_code() const { return m_code; }

	private:
		// Blocking request with a timeout (pumps HTTPDownloader::PollRequests()). Returns HTTP status or <0.
		s32 Request(const std::string& path, const std::string* post_body, std::string* response);

		std::string m_base_url;
		std::string m_code;
		std::string m_token;
		LobbyInfo m_peer_info;
		std::unique_ptr<HTTPDownloader> m_http;
	};

	// Default lobby. Can be overridden with the environment variable MULTIPS2_LOBBY.
	// TODO(USUARIO): replace with the real URL after `npx wrangler deploy` (see tools/multips2-lobby/README.md).
	static constexpr const char* DEFAULT_LOBBY_URL = "https://multips2-lobby.CAMBIAR.workers.dev";
} // namespace Netplay
