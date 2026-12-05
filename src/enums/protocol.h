// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once


enum ProtocolLimit {
	ProtocolJobLength = 16384,  // longest job message (bytes) either side accepts
	ProtocolResultLength = 512, // longest result line (bytes)
	ProtocolPathLength = 1024,  // longest path (UTF-16 units) either side handles
};
