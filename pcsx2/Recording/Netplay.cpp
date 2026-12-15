// SPDX-FileCopyrightText: 2002-2026 PCSX2 Dev Team
// SPDX-License-Identifier: GPL-3.0+

#include <algorithm>
#include <array>
#include <vector>

#include "Recording/Netplay.h"
#include "Recording/NetplayTransport.h"
#include "Recording/PadData.h"
#include "Host.h"
#include "SIO/Pad/Pad.h"
#include "SIO/Pad/PadBase.h"

#include "common/Console.h"
#include "common/Threading.h"
#include "common/Timer.h"

#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <string>

// needs proper testing: lockstep netplay, first iteration.
namespace Netplay
{

	using Input = std::array<u8, 18>;

	static constexpr u32 MAGIC = 0x3253504D; // "MPS2"
	static constexpr u16 PROTOCOL_VERSION = 1;
	static constexpr u32 MAX_INPUTS_PER_PACKET = 16;
	static constexpr double WAIT_TIMEOUT_SEC = 20.0;
	static constexpr double FIRST_WAIT_TIMEOUT_SEC = 300.0; // host waiting for the guest to join
	static constexpr double RESEND_INTERVAL_SEC = 0.010;

#pragma pack(push, 1)
	struct PacketHeader
	{
		u32 magic;
		u16 version;
		u16 count;
		u32 first_frame;
	};
#pragma pack(pop)

	enum class State
	{
		Uninitialized,
		Disabled,
		Running,
	};

	static State s_state = State::Uninitialized;
	static bool s_is_host = false;
	static bool s_got_first_packet = false;
	static u32 s_delay = 3;
	static u32 s_frame = 0;
	static std::unique_ptr<Transport> s_transport;
	static std::map<u32, Input> s_local;
	static std::map<u32, Input> s_remote;
	// Real (physical) state of each pad before we overrode it, see BeforePoll().
	static Input s_real_pad[2] = {};
	static bool s_have_real = false;

	static Input NeutralInput()
	{
		Input in = {};
		in[0] = 255;
		in[1] = 255;
		in[2] = in[3] = in[4] = in[5] = PadData::ANALOG_VECTOR_NEUTRAL;
		return in;
	}

	// Same byte order as the input recording file format.
	static Input Serialize(const PadData& d)
	{
		return {d.m_compactPressFlagsGroupOne, d.m_compactPressFlagsGroupTwo,
			std::get<0>(d.m_rightAnalog), std::get<1>(d.m_rightAnalog),
			std::get<0>(d.m_leftAnalog), std::get<1>(d.m_leftAnalog),
			std::get<1>(d.m_right), std::get<1>(d.m_left), std::get<1>(d.m_up), std::get<1>(d.m_down),
			std::get<1>(d.m_triangle), std::get<1>(d.m_circle), std::get<1>(d.m_cross), std::get<1>(d.m_square),
			std::get<1>(d.m_l1), std::get<1>(d.m_r1), std::get<1>(d.m_l2), std::get<1>(d.m_r2)};
	}


	static void Disable(const std::string& reason)
	{
		Console.Error("Multips2 netplay: %s", reason.c_str());
		Host::AddKeyedOSDMessage("Multips2Netplay", "Netplay: " + reason, 10.0f);
		s_transport.reset();
		s_state = State::Disabled;
	}


	static void Initialize()
	{
		s_state = State::Disabled;
		const char* cfg = std::getenv("MULTIPS2_NETPLAY");
		if (!cfg || !*cfg)
			return;

		if (const char* d = std::getenv("MULTIPS2_DELAY"))
			s_delay = static_cast<u32>(std::clamp(std::atoi(d), 1, 30));

		const std::string spec(cfg);
		if (spec.rfind("host:", 0) == 0)
		{
			s_is_host = true;
			const u16 bind_port = static_cast<u16>(std::atoi(spec.c_str() + 5));
			std::string err;
			s_transport = CreateUdpTransport(bind_port, "", 0, &err);
			if (!s_transport)
				return Disable(err);
		}
		else if (spec.rfind("join:", 0) == 0)
		{
			s_is_host = false;
			const std::string rest = spec.substr(5);
			const size_t colon = rest.rfind(':');
			if (colon == std::string::npos)
				return Disable("formato invalido, usa join:<ip>:<puerto>");
			const std::string ip = rest.substr(0, colon);
			const u16 port = static_cast<u16>(std::atoi(rest.c_str() + colon + 1));
			std::string err;
			s_transport = CreateUdpTransport(0, ip, port, &err);
			if (!s_transport)
				return Disable(err);
		}
		else
		{
			return Disable("MULTIPS2_NETPLAY debe empezar con host: o join:");
		}

		if (Pad::GetPad(1, 0)->GetType() == Pad::ControllerType::NotConnected)
			Console.Warning("Multips2 netplay: el Mando 2 esta desconectado en la configuracion; ponlo como DualShock 2.");

		s_frame = 0;
		s_got_first_packet = false;
		s_local.clear();
		s_remote.clear();
		s_state = State::Running;

		const std::string msg = s_is_host ? "anfitrion (Jugador 1), esperando al invitado..." : "invitado (Jugador 2), conectando...";
		Console.WriteLn("Multips2 netplay: %s retardo=%u", msg.c_str(), s_delay);
		Host::AddKeyedOSDMessage("Multips2Netplay", "Netplay: " + msg, 5.0f);
	}

	static void SendInputs()
	{
		if (s_local.empty())
			return;

		const u32 last = s_local.rbegin()->first;
		const u32 first = (last >= s_delay + MAX_INPUTS_PER_PACKET - 1) ? std::max(s_delay, last - MAX_INPUTS_PER_PACKET + 1) : s_delay;
		if (first > last)
			return;

		u8 buf[sizeof(PacketHeader) + MAX_INPUTS_PER_PACKET * sizeof(Input)];
		PacketHeader hdr = {MAGIC, PROTOCOL_VERSION, 0, first};
		size_t off = sizeof(PacketHeader);
		for (u32 f = first; f <= last; f++)
		{
			auto it = s_local.find(f);
			if (it == s_local.end())
				break;
			std::memcpy(buf + off, it->second.data(), sizeof(Input));
			off += sizeof(Input);
			hdr.count++;
		}
		std::memcpy(buf, &hdr, sizeof(hdr));
		s_transport->Send(buf, off);
	}

	static void ReceiveInputs()
	{
		std::vector<u8> pkt;
		while (s_transport && s_transport->Receive(&pkt))
		{
			if (pkt.size() < sizeof(PacketHeader))
				continue;

			PacketHeader hdr;
			std::memcpy(&hdr, pkt.data(), sizeof(hdr));
			if (hdr.magic != MAGIC)
				continue;
			if (hdr.version != PROTOCOL_VERSION)
				return Disable("el otro PC usa otra version de Multips2");
			if (pkt.size() < sizeof(PacketHeader) + hdr.count * sizeof(Input))
				continue;

			if (!s_got_first_packet)
			{
				s_got_first_packet = true;
				Host::AddKeyedOSDMessage("Multips2Netplay", "Netplay: conectado", 3.0f);
				Console.WriteLn("Multips2 netplay: conectado");
			}

			for (u32 i = 0; i < hdr.count; i++)
			{
				Input in;
				std::memcpy(in.data(), pkt.data() + sizeof(PacketHeader) + i * sizeof(Input), sizeof(Input));
				s_remote.emplace(hdr.first_frame + i, in);
			}
		}
	}

	void OnFrame()
	{
		if (s_state == State::Uninitialized)
			Initialize();
		if (s_state != State::Running)
			return;

		const u32 frame = s_frame++;

		// Remember the real pad state; it is restored before the next poll because input
		// sources only report changes and would otherwise build on top of our override.
		s_real_pad[0] = Serialize(PadData(0, 0));
		s_real_pad[1] = Serialize(PadData(1, 0));
		s_have_real = true;

		// Local input captured now is played s_delay frames later on both PCs.
		s_local[frame + s_delay] = s_real_pad[0];

		Input local_now = NeutralInput();
		Input remote_now = NeutralInput();
		if (frame >= s_delay)
		{
			local_now = s_local[frame];

			Common::Timer timer;
			double last_send = -1.0;
			const double timeout = s_got_first_packet ? WAIT_TIMEOUT_SEC : FIRST_WAIT_TIMEOUT_SEC;
			for (;;)
			{
				const double now = timer.GetTimeSeconds();
				if (last_send < 0.0 || now - last_send >= RESEND_INTERVAL_SEC)
				{
					SendInputs();
					last_send = now;
				}
				ReceiveInputs();
				if (s_state != State::Running)
					return;
				if (s_transport->HasFailed())
					return Disable("se perdio la conexion con el otro PC");
				if (auto it = s_remote.find(frame); it != s_remote.end())
				{
					remote_now = it->second;
					break;
				}
				if (now > timeout)
					return Disable("se perdio la conexion con el otro PC");
				Threading::Sleep(1);
			}
		}
		else
		{
			SendInputs();
			ReceiveInputs();
		}

		// Host = player 1 (port 0), guest = player 2 (port 1).
		const Input& p1 = s_is_host ? local_now : remote_now;
		const Input& p2 = s_is_host ? remote_now : local_now;
		PadData(0, 0, p1).OverrideActualController();
		PadData(1, 0, p2).OverrideActualController();

		// Keep memory bounded.
		if (frame > 120)
		{
			s_local.erase(s_local.begin(), s_local.lower_bound(frame - 120));
			s_remote.erase(s_remote.begin(), s_remote.lower_bound(frame - 120));
		}
	}

	void BeforePoll()
	{
		if (s_state != State::Running || !s_have_real)
			return;
		PadData(0, 0, s_real_pad[0]).OverrideActualController();
		PadData(1, 0, s_real_pad[1]).OverrideActualController();
	}

	void Shutdown()
	{
		s_have_real = false;
		s_transport.reset();
		s_state = State::Uninitialized;
		s_got_first_packet = false;
	}

	bool IsActive()
	{
		return s_state == State::Running;
	}
} // namespace Netplay
