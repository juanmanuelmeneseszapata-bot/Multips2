// SPDX-FileCopyrightText: 2002-2026 PCSX2 Dev Team
// SPDX-License-Identifier: GPL-3.0+

#include "Recording/NetplayIce.h"

#include <juice/juice.h>

#include <atomic>
#include <cstring>
#include <deque>
#include <mutex>

// needs proper testing: only verified with two agents on the same machine so far (fase 5).
namespace Netplay
{
	namespace
	{
		static constexpr size_t MAX_QUEUED_PACKETS = 1024;

		class JuiceTransport final : public IceTransport
		{
		public:
			~JuiceTransport() override
			{
				// juice_destroy() joins libjuice's thread, so no callback runs after this.
				if (m_agent)
					juice_destroy(m_agent);
			}

			bool Init(const IceConfig& config, std::string* error)
			{
				m_config = config; // keep the strings alive while the agent uses them

				m_turn.reserve(m_config.turn.size());
				for (const IceServer& t : m_config.turn)
				{
					juice_turn_server_t s = {};
					s.host = t.host.c_str();
					s.port = t.port;
					s.username = t.username.c_str();
					s.password = t.password.c_str();
					m_turn.push_back(s);
				}

				juice_config_t jc = {};
				jc.concurrency_mode = JUICE_CONCURRENCY_MODE_THREAD;
				jc.stun_server_host = m_config.stun.host.empty() ? nullptr : m_config.stun.host.c_str();
				jc.stun_server_port = m_config.stun.port;
				jc.turn_servers = m_turn.empty() ? nullptr : m_turn.data();
				jc.turn_servers_count = static_cast<int>(m_turn.size());
				jc.local_port_range_begin = m_config.port_range_begin;
				jc.local_port_range_end = m_config.port_range_end;
				jc.cb_state_changed = &OnStateChanged;
				jc.cb_gathering_done = &OnGatheringDone;
				jc.cb_recv = &OnRecv;
				jc.user_ptr = this;

				juice_set_log_level(JUICE_LOG_LEVEL_WARN);
				m_agent = juice_create(&jc);
				if (!m_agent)
				{
					*error = "no se pudo crear el agente ICE";
					return false;
				}
				if (juice_gather_candidates(m_agent) != JUICE_ERR_SUCCESS)
				{
					*error = "no se pudieron obtener las direcciones de red";
					return false;
				}
				return true;
			}

			bool Send(const void* data, size_t size) override
			{
				if (!IsConnected())
					return true; // not an error: lockstep resends until the peer answers
				const int r = juice_send(m_agent, static_cast<const char*>(data), size);
				return r == JUICE_ERR_SUCCESS || r == JUICE_ERR_AGAIN; // AGAIN = buffer full, packet dropped like UDP
			}

			bool Receive(std::vector<u8>* out) override
			{
				std::lock_guard lock(m_mutex);
				if (m_queue.empty())
					return false;
				*out = std::move(m_queue.front());
				m_queue.pop_front();
				return true;
			}

			bool IsConnected() const override
			{
				const juice_state_t s = m_state.load();
				return s == JUICE_STATE_CONNECTED || s == JUICE_STATE_COMPLETED;
			}

			bool HasFailed() const override { return m_state.load() == JUICE_STATE_FAILED; }

			std::string Describe() const override
			{
				if (!IsConnected())
					return juice_state_to_string(m_state.load());

				char local[JUICE_MAX_CANDIDATE_SDP_STRING_LEN] = {};
				char remote[JUICE_MAX_CANDIDATE_SDP_STRING_LEN] = {};
				if (juice_get_selected_candidates(m_agent, local, sizeof(local), remote, sizeof(remote)) != JUICE_ERR_SUCCESS)
					return "internet";
				// Candidate lines end with "typ host|srflx|prflx|relay".
				if (std::strstr(local, "typ relay") || std::strstr(remote, "typ relay"))
					return "rele TURN";
				if (std::strstr(local, "typ host") && std::strstr(remote, "typ host"))
					return "directa (misma red)";
				return "internet P2P";
			}

			bool IsGatheringDone() const override { return m_gathering_done.load(); }

			std::string GetLocalDescription() const override
			{
				char sdp[JUICE_MAX_SDP_STRING_LEN] = {};
				if (juice_get_local_description(m_agent, sdp, sizeof(sdp)) != JUICE_ERR_SUCCESS)
					return {};
				return sdp;
			}

			bool SetRemoteDescription(const std::string& description, std::string* error) override
			{
				if (juice_set_remote_description(m_agent, description.c_str()) != JUICE_ERR_SUCCESS)
				{
					*error = "la descripcion del otro PC no es valida";
					return false;
				}
				// Non-trickle: the description already carries every candidate.
				juice_set_remote_gathering_done(m_agent);
				return true;
			}

		private:
			static void OnStateChanged(juice_agent_t*, juice_state_t state, void* user)
			{
				static_cast<JuiceTransport*>(user)->m_state.store(state);
			}

			static void OnGatheringDone(juice_agent_t*, void* user)
			{
				static_cast<JuiceTransport*>(user)->m_gathering_done.store(true);
			}

			static void OnRecv(juice_agent_t*, const char* data, size_t size, void* user)
			{
				auto* self = static_cast<JuiceTransport*>(user);
				std::lock_guard lock(self->m_mutex);
				if (self->m_queue.size() >= MAX_QUEUED_PACKETS)
					self->m_queue.pop_front(); // CPU thread is stalled; old inputs are resent anyway
				self->m_queue.emplace_back(reinterpret_cast<const u8*>(data), reinterpret_cast<const u8*>(data) + size);
			}

			IceConfig m_config;
			std::vector<juice_turn_server_t> m_turn;
			juice_agent_t* m_agent = nullptr;
			std::atomic<juice_state_t> m_state{JUICE_STATE_DISCONNECTED};
			std::atomic<bool> m_gathering_done{false};
			std::mutex m_mutex;
			std::deque<std::vector<u8>> m_queue;
		};
	} // namespace

	std::unique_ptr<IceTransport> IceTransport::Create(const IceConfig& config, std::string* error)
	{
		auto t = std::make_unique<JuiceTransport>();
		if (!t->Init(config, error))
			return nullptr;
		return t;
	}
} // namespace Netplay
