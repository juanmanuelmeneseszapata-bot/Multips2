// SPDX-FileCopyrightText: 2002-2026 PCSX2 Dev Team
// SPDX-License-Identifier: GPL-3.0+

#include "Recording/NetplayRoomCode.h"

namespace Netplay::RoomCode
{
	std::optional<std::string> Normalize(std::string_view input)
	{
		std::string out;
		out.reserve(LENGTH);
		for (char ch : input)
		{
			if (ch == '-' || ch == ' ')
				continue;
			if (ch >= 'a' && ch <= 'z')
				ch = static_cast<char>(ch - 'a' + 'A');
			if (ch == 'O')
				ch = '0';
			else if (ch == 'I' || ch == 'L')
				ch = '1';
			if (ALPHABET.find(ch) == std::string_view::npos)
				return std::nullopt;
			out.push_back(ch);
			if (out.size() > LENGTH)
				return std::nullopt;
		}
		if (out.size() != LENGTH)
			return std::nullopt;
		return out;
	}

	std::string Format(std::string_view code)
	{
		if (code.size() != LENGTH)
			return std::string(code);
		std::string out(code.substr(0, 3));
		out.push_back('-');
		out.append(code.substr(3));
		return out;
	}
} // namespace Netplay::RoomCode
