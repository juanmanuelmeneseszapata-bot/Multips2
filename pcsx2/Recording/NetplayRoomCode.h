// SPDX-FileCopyrightText: 2002-2026 PCSX2 Dev Team
// SPDX-License-Identifier: GPL-3.0+

#pragma once

#include <optional>
#include <string>
#include <string_view>

// Multips2: room codes for internet netplay ("K7P-Q2M").
// Crockford Base32 (no I, L, O, U). Must match tools/multips2-lobby/src/room-code.js.
namespace Netplay::RoomCode
{
	static constexpr std::string_view ALPHABET = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";
	static constexpr size_t LENGTH = 6;

	// Accepts what a person types ("k7p-q2m", "K7P Q2M", "o" for "0", "i"/"l" for "1").
	// Returns the canonical 6-char code, or nullopt if it is not valid.
	std::optional<std::string> Normalize(std::string_view input);

	// "K7PQ2M" -> "K7P-Q2M" for display.
	std::string Format(std::string_view code);
} // namespace Netplay::RoomCode
