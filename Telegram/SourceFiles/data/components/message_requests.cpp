/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "data/components/message_requests.h"

#include "api/api_common.h"
#include "apiwrap.h"
#include "base/call_delayed.h"
#include "base/random.h"
#include "core/application.h"
#include "core/core_settings.h"
#include "data/notify/data_notify_settings.h"
#include "data/data_folder.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "history/history.h"
#include "history/history_item.h"
#include "main/main_account.h"
#include "main/main_domain.h"
#include "main/main_session.h"
#include "window/notifications_manager.h"

namespace Data {
namespace {

constexpr auto kHistoryLimit = 20;
constexpr auto kAutoReplyMinDelay = crl::time(1000);
constexpr auto kAutoReplyDelaySpread = 3000;
constexpr auto kEnabledPref = std::string_view("hachi_requests_folder");
constexpr auto kSilencePref = std::string_view("hachi_requests_silence");
constexpr auto kAutoReplyPref = std::string_view("hachi_requests_reply");
constexpr auto kTextPref = std::string_view("hachi_requests_reply_text");
constexpr auto kStatesPrefPrefix = "hachi_requests_states_";

// Shared with the Android client, every device recognises a reply by it.
const auto kSignature = u"- sent by hachigram"_q;
const auto kDefaultText = u"Hey! I do not take unsolicited PMs, and will "
	"likely not see this unless I am expecting it. Please ask to PM in "
	"the group you found me in if not already done so :)"_q;

struct Options {
	bool enabled = false;
	bool silence = false;
	bool autoReply = false;
	QString text;
};

[[nodiscard]] Options &Current() {
	static auto result = [] {
		auto &settings = Core::App().settings();
		return Options{
			.enabled = settings.readPref<bool>(kEnabledPref),
			.silence = settings.readPref<bool>(kSilencePref),
			.autoReply = settings.readPref<bool>(kAutoReplyPref),
			.text = QString::fromUtf8(
				settings.readPref<QByteArray>(
					kTextPref,
					kDefaultText.toUtf8())),
		};
	}();
	return result;
}

[[nodiscard]] bool IsAutoReply(const QString &text) {
	return text.trimmed().endsWith(kSignature);
}

[[nodiscard]] bool Unsolicited(not_null<UserData*> user) {
	return !user->isBot()
		&& !user->isSelf()
		&& !user->isSupport()
		&& !user->isInaccessible()
		&& !user->isContact()
		&& !user->isServiceUser()
		&& !user->isRepliesChat()
		&& !user->isVerifyCodes();
}

} // namespace

MessageRequests::MessageRequests(not_null<Main::Session*> session)
: _session(session)
, _prefKey(kStatesPrefPrefix + std::to_string(session->userId().bare)) {
	load();

	_session->data().newItemAdded(
	) | rpl::on_next([=](not_null<HistoryItem*> item) {
		itemAdded(item);
	}, _lifetime);
}

bool MessageRequests::Enabled() {
	return Current().enabled;
}

bool MessageRequests::Silence() {
	return Current().silence;
}

bool MessageRequests::AutoReply() {
	return Current().autoReply;
}

QString MessageRequests::AutoReplyText() {
	return Current().text;
}

void MessageRequests::SetEnabled(bool value) {
	if (Current().enabled == value) {
		return;
	}
	Current().enabled = value;
	Core::App().settings().writePref<bool>(kEnabledPref, value);
	RefreshEverywhere();
}

void MessageRequests::SetSilence(bool value) {
	if (Current().silence == value) {
		return;
	}
	Current().silence = value;
	Core::App().settings().writePref<bool>(kSilencePref, value);
	RefreshEverywhere();
}

void MessageRequests::SetAutoReply(bool value) {
	if (Current().autoReply == value) {
		return;
	}
	Current().autoReply = value;
	Core::App().settings().writePref<bool>(kAutoReplyPref, value);
}

void MessageRequests::SetAutoReplyText(const QString &text) {
	if (Current().text == text) {
		return;
	}
	Current().text = text;
	Core::App().settings().writePref<QByteArray>(
		kTextPref,
		text.toUtf8());
}

void MessageRequests::RefreshEverywhere() {
	for (const auto &[index, account] : Core::App().domain().accounts()) {
		if (const auto session = account->maybeSession()) {
			session->messageRequests().refreshAll();
		}
	}
}

void MessageRequests::load() {
	auto &settings = Core::App().settings();
	const auto raw = settings.readPref<QByteArray>(_prefKey);
	for (const auto &entry : raw.split(',')) {
		const auto parts = entry.split(':');
		if (parts.size() != 2) {
			continue;
		}
		const auto id = parts[0].toULongLong();
		const auto state = parts[1].toInt();
		if (id
			&& state >= int(State::Request)
			&& state <= int(State::Answered)) {
			const auto peerId = peerFromUser(UserId(id));
			_states.emplace(peerId, State(state));
		}
	}
}

void MessageRequests::save() {
	auto list = QByteArrayList();
	list.reserve(_states.size());
	for (const auto &[id, state] : _states) {
		const auto bare = quint64(peerToUser(id).bare);
		list.push_back(QByteArray::number(bare)
			+ ':'
			+ QByteArray::number(int(state)));
	}
	Core::App().settings().writePref<QByteArray>(
		_prefKey,
		list.join(','));
}

void MessageRequests::remember(not_null<PeerData*> peer, State state) {
	_states[peer->id] = state;
	save();
}

auto MessageRequests::lookup(not_null<const PeerData*> peer) const
-> std::optional<State> {
	const auto i = _states.find(peer->id);
	return (i != end(_states)) ? i->second : std::optional<State>();
}

bool MessageRequests::isRequest(not_null<const PeerData*> peer) const {
	const auto state = lookup(peer);
	return (state == State::Request) || (state == State::Answered);
}

bool MessageRequests::silenced(not_null<const PeerData*> peer) const {
	return Enabled() && Silence() && peer->isUser() && isRequest(peer);
}

Folder *MessageRequests::adjustFolder(
		not_null<History*> history,
		Folder *folder) {
	if (!Enabled() || !isRequest(history->peer)) {
		return folder;
	}
	_cloudFolders[history] = folder;
	return _session->data().folder(Folder::kRequestsId);
}

void MessageRequests::forget(not_null<PeerData*> peer) {
	_pending.remove(peer->id);
	if (const auto history = _session->data().historyLoaded(peer)) {
		_cloudFolders.remove(history);
	}
	if (_states.remove(peer->id)) {
		save();
	}
}

void MessageRequests::itemAdded(not_null<HistoryItem*> item) {
	const auto history = item->history();
	const auto user = history->peer->asUser();
	if (!Enabled()
		|| !user
		|| user->isBot()
		|| user->isSelf()
		|| item->isService()) {
		return;
	} else if (item->out()) {
		outgoingObserved(history, item);
		return;
	}
	const auto id = user->id;
	if (_states.contains(id)
		|| _pending.contains(id)
		|| !Unsolicited(user)) {
		return;
	} else if (history->outboxReadTillId() > 0) {
		remember(user, State::Accepted);
		return;
	}
	_pending.emplace(id);
	checkServer(history, true);
}

void MessageRequests::dialogApplied(not_null<History*> history) {
	const auto user = history->peer->asUser();
	if (!Enabled()
		|| !user
		|| !history->unreadCount()
		|| history->outboxReadTillId() > 0
		|| _states.contains(user->id)
		|| _pending.contains(user->id)
		|| !Unsolicited(user)) {
		return;
	}
	_pending.emplace(user->id);
	checkServer(history, false);
}

void MessageRequests::outgoingObserved(
		not_null<History*> history,
		not_null<HistoryItem*> item) {
	const auto peer = history->peer;
	const auto previous = lookup(peer);
	if (IsAutoReply(item->originalText().text)) {
		if (previous == State::Accepted
			|| previous == State::Answered) {
			return;
		}
		remember(peer, State::Answered);
		if (!previous) {
			refresh(history);
		}
	} else if (previous != State::Accepted) {
		remember(peer, State::Accepted);
		if (previous) {
			refresh(history);
		}
	}
}

void MessageRequests::requestVerdict(
		not_null<History*> history,
		Fn<void(std::optional<Verdict>)> done) {
	_session->api().request(MTPmessages_GetHistory(
		history->peer->input(),
		MTP_int(0),
		MTP_int(0),
		MTP_int(0),
		MTP_int(kHistoryLimit),
		MTP_int(0),
		MTP_int(0),
		MTP_long(0)
	)).done(crl::guard(this, [=](const MTPmessages_Messages &result) {
		auto verdict = Verdict::NoOutgoing;
		const auto process = [&](const QVector<MTPMessage> &list) {
			for (const auto &message : list) {
				if (message.type() != mtpc_message) {
					continue;
				}
				const auto &data = message.c_message();
				const auto text = qs(data.vmessage());
				if (!data.is_out()) {
					continue;
				} else if (!IsAutoReply(text)) {
					verdict = Verdict::Accepted;
					return;
				}
				verdict = Verdict::AutoReplied;
			}
		};
		result.match([](const MTPDmessages_messagesNotModified &) {
		}, [&](const auto &data) { process(data.vmessages().v); });
		done(verdict);
	})).fail(crl::guard(this, [=] { done(std::nullopt); })).send();
}

void MessageRequests::checkServer(not_null<History*> history, bool reply) {
	const auto peer = history->peer;
	requestVerdict(history, [=](std::optional<Verdict> verdict) {
		_pending.remove(peer->id);
		if (!verdict || lookup(peer)) {
			return;
		}
		switch (*verdict) {
		case Verdict::Accepted:
			remember(peer, State::Accepted);
			break;
		case Verdict::AutoReplied:
			remember(peer, State::Answered);
			refresh(history);
			break;
		case Verdict::NoOutgoing:
			remember(peer, State::Request);
			refresh(history);
			if (reply) {
				scheduleAutoReply(history);
			}
			break;
		}
	});
}

void MessageRequests::scheduleAutoReply(not_null<History*> history) {
	const auto text = AutoReplyText().trimmed();
	if (!AutoReply() || text.isEmpty()) {
		return;
	}
	const auto peer = history->peer;
	const auto delay = kAutoReplyMinDelay
		+ base::RandomIndex(kAutoReplyDelaySpread);
	const auto send = [=] {
		if (lookup(peer) != State::Request) {
			return;
		}
		requestVerdict(history, [=](std::optional<Verdict> verdict) {
			if (!verdict || lookup(peer) != State::Request) {
				return;
			}
			switch (*verdict) {
			case Verdict::Accepted:
				remember(peer, State::Accepted);
				refresh(history);
				break;
			case Verdict::AutoReplied:
				remember(peer, State::Answered);
				break;
			case Verdict::NoOutgoing:
				sendAutoReply(history, text);
				break;
			}
		});
	};
	base::call_delayed(delay, this, send);
}

void MessageRequests::sendAutoReply(
		not_null<History*> history,
		const QString &text) {
	remember(history->peer, State::Answered);

	auto action = Api::SendAction(history);
	action.clearDraft = false;
	auto message = Api::MessageToSend(action);
	message.textWithTags = { text + u"\n\n"_q + kSignature };
	_session->api().sendMessage(std::move(message));
}

void MessageRequests::refresh(not_null<History*> history) {
	const auto peer = history->peer;
	if (history->folderKnown()) {
		const auto i = _cloudFolders.find(history);
		const auto cloud = (i != end(_cloudFolders))
			? i->second
			: history->folder();
		if (i != end(_cloudFolders)) {
			_cloudFolders.erase(i);
		}
		if (cloud) {
			history->setFolder(cloud);
		} else {
			history->clearFolder();
		}
	}
	history->setMuted(_session->data().notifySettings().isMuted(peer));
	if (silenced(peer)) {
		Core::App().notifications().clearFromHistory(history);
	}
}

void MessageRequests::refreshAll() {
	for (const auto &[id, state] : _states) {
		const auto history = (state != State::Accepted)
			? _session->data().historyLoaded(id)
			: nullptr;
		if (history) {
			refresh(history);
		}
	}
}

} // namespace Data
