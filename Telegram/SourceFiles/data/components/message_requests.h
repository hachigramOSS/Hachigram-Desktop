/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "base/weak_ptr.h"

class History;
class HistoryItem;
class PeerData;
class UserData;

namespace Main {
class Session;
} // namespace Main

namespace Data {

class Folder;

class MessageRequests final : public base::has_weak_ptr {
public:
	explicit MessageRequests(not_null<Main::Session*> session);

	[[nodiscard]] static bool Enabled();
	[[nodiscard]] static bool Silence();
	[[nodiscard]] static bool AutoReply();
	[[nodiscard]] static QString AutoReplyText();
	static void SetEnabled(bool value);
	static void SetSilence(bool value);
	static void SetAutoReply(bool value);
	static void SetAutoReplyText(const QString &text);

	[[nodiscard]] bool isRequest(not_null<const PeerData*> peer) const;
	[[nodiscard]] bool silenced(not_null<const PeerData*> peer) const;
	[[nodiscard]] Folder *adjustFolder(
		not_null<History*> history,
		Folder *folder);
	void dialogApplied(not_null<History*> history);
	void forget(not_null<PeerData*> peer);

private:
	enum class State : uchar {
		Request = 1,
		Accepted = 2,
		Answered = 3,
	};
	enum class Verdict : uchar {
		NoOutgoing,
		AutoReplied,
		Accepted,
	};

	static void RefreshEverywhere();

	void load();
	void save();
	void remember(not_null<PeerData*> peer, State state);
	[[nodiscard]] std::optional<State> lookup(
		not_null<const PeerData*> peer) const;

	void itemAdded(not_null<HistoryItem*> item);
	void outgoingObserved(
		not_null<History*> history,
		not_null<HistoryItem*> item);
	void checkServer(not_null<History*> history, bool reply);
	void requestVerdict(
		not_null<History*> history,
		Fn<void(std::optional<Verdict>)> done);
	void scheduleAutoReply(not_null<History*> history);
	void sendAutoReply(not_null<History*> history, const QString &text);
	void refresh(not_null<History*> history);
	void refreshAll();

	const not_null<Main::Session*> _session;
	const std::string _prefKey;

	base::flat_map<PeerId, State> _states;
	base::flat_set<PeerId> _pending;
	base::flat_map<not_null<History*>, Folder*> _cloudFolders;

	rpl::lifetime _lifetime;

};

} // namespace Data
