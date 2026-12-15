// SPDX-FileCopyrightText: 2002-2026 PCSX2 Dev Team
// SPDX-License-Identifier: GPL-3.0+

// Two ICE agents on the same machine must find each other and exchange datagrams.
// No STUN server is used, so the test needs no internet access.
// Added to core_test by TODO(NEMOTRON-1), once libjuice is in 3rdparty.

#include "Recording/NetplayIce.h"

#include <gtest/gtest.h>

#include <chrono>
#include <cstring>
#include <thread>

using namespace Netplay;

template <typename Pred>
static bool WaitFor(Pred pred, int timeout_ms)
{
	for (int waited = 0; waited < timeout_ms; waited += 10)
	{
		if (pred())
			return true;
		std::this_thread::sleep_for(std::chrono::milliseconds(10));
	}
	return pred();
}

TEST(NetplayIce, LoopbackConnectAndSend)
{
	IceConfig config;
	config.stun.host.clear();
	std::string error;
	auto a = IceTransport::Create(config, &error);
	auto b = IceTransport::Create(config, &error);
	ASSERT_TRUE(a && b) << error;

	ASSERT_TRUE(WaitFor([&] { return a->IsGatheringDone() && b->IsGatheringDone(); }, 5000));
	const std::string desc_a = a->GetLocalDescription();
	const std::string desc_b = b->GetLocalDescription();
	EXPECT_NE(desc_a.find("a=candidate:"), std::string::npos);
	EXPECT_LT(desc_a.size(), 4096u); // fits in the lobby

	ASSERT_TRUE(b->SetRemoteDescription(desc_a, &error)) << error;
	ASSERT_TRUE(a->SetRemoteDescription(desc_b, &error)) << error;
	ASSERT_TRUE(WaitFor([&] { return a->IsConnected() && b->IsConnected(); }, 10000));
	EXPECT_FALSE(a->HasFailed());

	const char msg[] = "MPS2 hola";
	std::vector<u8> got;
	ASSERT_TRUE(WaitFor([&] { a->Send(msg, sizeof(msg)); return b->Receive(&got); }, 3000));
	ASSERT_EQ(got.size(), sizeof(msg));
	EXPECT_EQ(std::memcmp(got.data(), msg, sizeof(msg)), 0);
}

TEST(NetplayIce, RejectsGarbageDescription)
{
	IceConfig config;
	config.stun.host.clear();
	std::string error;
	auto a = IceTransport::Create(config, &error);
	ASSERT_TRUE(a) << error;
	EXPECT_FALSE(a->SetRemoteDescription("esto no es una descripcion", &error));
}
