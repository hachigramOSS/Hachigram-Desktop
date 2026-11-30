/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

namespace Hachi {

enum class Option : uchar {
	LowercaseUi,
	ExactCounts,
	HideStories,
	HideProxySponsor,
	ShowSeconds,

	kCount,
};

[[nodiscard]] bool Enabled(Option option);
[[nodiscard]] rpl::producer<bool> Value(Option option);
void Set(Option option, bool enabled);

void ApplyOnStart();

[[nodiscard]] QString FormatMessageTime(QTime time);

} // namespace Hachi
