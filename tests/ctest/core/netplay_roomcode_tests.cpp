// SPDX-FileCopyrightText: 2002-2026 PCSX2 Dev Team
// SPDX-License-Identifier: GPL-3.0+

#include "Recording/NetplayRoomCode.h"

#include <gtest/gtest.h>

using namespace Netplay;

TEST(NetplayRoomCode, NormalizesWhatPeopleType)
{
	EXPECT_EQ(RoomCode::Normalize("K7PQ2M").value_or(""), "K7PQ2M");
	EXPECT_EQ(RoomCode::Normalize("k7p-q2m").value_or(""), "K7PQ2M");
	EXPECT_EQ(RoomCode::Normalize(" K7P Q2M ").value_or(""), "K7PQ2M");
	// Letters that look like digits are read as the digit.
	EXPECT_EQ(RoomCode::Normalize("oil-abc").value_or(""), "011ABC");
}

TEST(NetplayRoomCode, RejectsInvalidCodes)
{
	EXPECT_FALSE(RoomCode::Normalize(""));
	EXPECT_FALSE(RoomCode::Normalize("ABCDE"));
	EXPECT_FALSE(RoomCode::Normalize("ABCDEFG"));
	EXPECT_FALSE(RoomCode::Normalize("ABCDEU")); // U is not in Crockford Base32
	EXPECT_FALSE(RoomCode::Normalize("ABC_DE"));
}

TEST(NetplayRoomCode, Formats)
{
	EXPECT_EQ(RoomCode::Format("K7PQ2M"), "K7P-Q2M");
	EXPECT_EQ(RoomCode::Normalize(RoomCode::Format("K7PQ2M")).value_or(""), "K7PQ2M");
}
