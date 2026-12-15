// SPDX-FileCopyrightText: 2002-2026 PCSX2 Dev Team
// SPDX-License-Identifier: GPL-3.0+

#include "Recording/NetplayLobby.h"
#include "Recording/NetplayRoomCode.h"

#include "common/HTTPDownloader.h"

// SKELETON (fase 5). Every TODO(NEMOTRON-4) below must be filled in; see
// docs/multips2/TAREAS-FASE5.md for the exact acceptance tests. Claude reviews before merging.
namespace Netplay
{
	LobbyClient::LobbyClient(std::string base_url)
		: m_base_url(std::move(base_url))
	{
		// Remove a trailing '/' so paths can be appended.
		while (!m_base_url.empty() && m_base_url.back() == '/')
			m_base_url.pop_back();
		m_http = HTTPDownloader::Create();
		if (m_http)
			m_http->SetTimeout(10.0f);
	}

	LobbyClient::~LobbyClient()
	{
		Close();
	}

	s32 LobbyClient::Request(const std::string& path, const std::string* post_body, std::string* response)
	{
		// TODO(NEMOTRON-4a): CreateRequest / CreatePostRequest on m_http with m_base_url + path, callback stores
		// status and body into locals, then loop { m_http->PollRequests(); sleep 10 ms } until the callback ran
		// (m_http->WaitForAllRequests() is fine too). Return the status code (HTTP_STATUS_* < 0 on failure).
		(void)path;
		(void)post_body;
		(void)response;
		return HTTPDownloader::HTTP_STATUS_ERROR;
	}

	bool LobbyClient::CreateRoom(const LobbyInfo& info, std::string* error)
	{
		// TODO(NEMOTRON-4b): body {"v":1,"info":{"protocol":..,"build":..,"serial":..,"crc":..}} built with rapidjson
		// (never by string concatenation). 201 -> parse "code" and "token" into m_code / m_token.
		// Any other status -> *error = "no se pudo crear la sala (servidor de salas: <status>)".
		(void)info;
		*error = "crear sala: sin implementar (TODO NEMOTRON-4b)";
		return false;
	}

	bool LobbyClient::JoinRoom(const std::string& code, const LobbyInfo& info, std::string* error)
	{
		const std::optional<std::string> normalized = RoomCode::Normalize(code);
		if (!normalized)
		{
			*error = "codigo de sala invalido (son 6 letras/numeros, ej. K7P-Q2M)";
			return false;
		}
		m_code = *normalized;

		// TODO(NEMOTRON-4c): POST /v1/rooms/{m_code}/join. 200 -> m_token and m_peer_info from "host_info".
		// 404 -> "la sala no existe o ya caduco"; 409 -> "la sala ya esta llena".
		// Then compare m_peer_info with info: different build -> "el anfitrion usa otra version de Multips2";
		// different serial/crc -> "el anfitrion juega a <serial>, tu a <serial>". Return false in those cases.
		(void)info;
		*error = "unirse a sala: sin implementar (TODO NEMOTRON-4c)";
		return false;
	}

	IceConfig LobbyClient::GetIceConfig()
	{
		IceConfig config; // default: public Cloudflare STUN, no TURN
		// TODO(NEMOTRON-4d): POST /v1/rooms/{m_code}/ice-servers {"token"}. Use the first "stun" entry and every
		// "turn" entry (username/credential -> IceServer::username/password). On any error keep the defaults.
		return config;
	}

	bool LobbyClient::PublishDescription(const std::string& description, std::string* error)
	{
		// TODO(NEMOTRON-4e): POST /v1/rooms/{m_code}/description {"token","description"}; 200 -> true.
		(void)description;
		*error = "publicar descripcion: sin implementar (TODO NEMOTRON-4e)";
		return false;
	}

	std::optional<std::string> LobbyClient::PollPeerDescription(std::string* error)
	{
		// TODO(NEMOTRON-4f): GET /v1/rooms/{m_code}/peer?token={m_token}. 204 -> nullopt (keep waiting).
		// 200 -> fill m_peer_info from "info" and return "description". 404 -> *error = "la sala caduco".
		*error = "esperar al otro PC: sin implementar (TODO NEMOTRON-4f)";
		return std::nullopt;
	}

	void LobbyClient::Close()
	{
		if (m_token.empty())
			return;
		// TODO(NEMOTRON-4g): POST /v1/rooms/{m_code}/close {"token"}; ignore the result.
		m_token.clear();
	}
} // namespace Netplay
