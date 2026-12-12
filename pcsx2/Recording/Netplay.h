// SPDX-FileCopyrightText: 2002-2026 PCSX2 Dev Team
// SPDX-License-Identifier: GPL-3.0+

#pragma once

// Multips2 netplay (fase 2, tramo 1): lockstep input sync over UDP between two peers.
// Enabled with the environment variable MULTIPS2_NETPLAY:
//   host:<port>          -> this PC is player 1 and waits for the guest
//   join:<ip>:<port>     -> this PC is player 2 and connects to the host
// Optional MULTIPS2_DELAY=<frames> (default 3). Both PCs must use the same value.
namespace Netplay
{
	// Called once per frame, right before the input sources are polled.
	// Restores the real local pad state that OnFrame() overwrote, so polling only applies real changes.
	void BeforePoll();

	// Called once per frame, right after the local pads were polled.
	void OnFrame();

	// Called when the VM shuts down.
	void Shutdown();

	bool IsActive();
} // namespace Netplay
