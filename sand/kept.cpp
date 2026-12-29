// Sandgram. GPL-3.0-or-later with OpenSSL exception.
#include "ui/effects/sand_kept.h"

#include "data/data_document.h"
#include "data/data_document_media.h"
#include "data/data_file_origin.h"
#include "data/data_peer.h"
#include "data/data_photo.h"
#include "data/data_photo_media.h"
#include "data/data_session.h"
#include "history/history.h"
#include "history/history_item.h"
#include "main/main_session.h"
#include "storage/details/storage_file_utilities.h"

#include <algorithm>
#include <cstring>
#include <deque>
#include <map>
#include <set>

namespace SandKept {
namespace {

// Keep recent TL objects by shared reference. Only confirmed deletions
// reach disk, using the account's own encrypted local storage.
constexpr auto kRecent = 4096;
constexpr auto kLimit = 1000;
constexpr auto kMaxBytes = 16 * 1024 * 1024;
constexpr auto kVersion = quint32(1);

struct Record {
	MTPMessage message;
	QByteArray encoded;
};
struct Store {
	bool enabled = false;
	bool queued = false;
	std::set<FullMsgId> live;
	std::map<FullMsgId, MTPMessage> recent;
	std::deque<FullMsgId> queue;
	std::map<FullMsgId, Record> saved;
	int bytes = 0;
};
using Session = Main::Session;

QString Name(Session *session) {
	return u"sandkept_"_q + QString::number(qulonglong(session->uniqueId()));
}

void Save(Session *session, const Store &s) {
	auto &local = session->local();
	const auto key = local.peekLegacyLocalKey();
	if (!key) return;
	Storage::details::EncryptedDescriptor data(s.bytes + 32 + 4 * s.saved.size());
	data.stream << kVersion << quint64(session->uniqueId()) << s.enabled
		<< quint32(s.saved.size());
	for (const auto &[id, record] : s.saved) {
		data.stream << record.encoded;
	}
	Storage::details::FileWriteDescriptor file(Name(session), local.basePath());
	file.writeEncrypted(data, key);
}

void Load(Session *session, Store &s) {
	auto &local = session->local();
	const auto key = local.peekLegacyLocalKey();
	Storage::details::FileReadDescriptor file;
	if (!key || !Storage::details::ReadEncryptedFile(
			file, Name(session), local.basePath(), key)) {
		return;
	}
	quint32 version = 0, count = 0;
	quint64 owner = 0;
	bool on = false;
	file.stream >> version >> owner >> on >> count;
	if (!on || owner != session->uniqueId() || version != kVersion || count > kLimit) return;
	s.enabled = true;
	for (auto i = quint32(0); i < count; ++i) {
		auto bytes = QByteArray();
		file.stream >> bytes;
		if (file.stream.status() != QDataStream::Ok || bytes.size() > kMaxBytes - s.bytes) break;
		if (bytes.isEmpty() || bytes.size() % sizeof(mtpPrime)) continue;
		auto buffer = mtpBuffer();
		buffer.resize(bytes.size() / sizeof(mtpPrime));
		std::memcpy(buffer.data(), bytes.constData(), bytes.size());
		const auto end = buffer.constData() + buffer.size();
		const mtpPrime *from = buffer.constData();
		auto message = MTPMessage();
		if (!message.read(from, end) || from != end || message.type() != mtpc_message) continue;
		const auto &m = message.c_message();
		const auto id = FullMsgId(peerFromMTP(m.vpeer_id()), MsgId(m.vid().v));
		if (m.vttl_period() || !id || s.saved.count(id)) continue;
		s.bytes += int(bytes.size());
		s.saved.emplace(id, Record{ message, bytes });
	}
}

auto &Stores() {
	static auto stores = std::map<Session*, Store>();
	return stores;
}

Store &Get(Session *session) {
	auto [i, added] = Stores().try_emplace(session);
	if (added) {
		session->lifetime().add([session] { Stores().erase(session); });
		Load(session, i->second);
	}
	return i->second;
}

// Coalesce a batch deletion into one encrypted write.
void ScheduleSave(Session *session, Store &s) {
	if (s.queued) return;
	s.queued = true;
	crl::on_main(session, [session] {
		const auto i = Stores().find(session);
		if (i != Stores().end() && i->second.queued) {
			i->second.queued = false;
			Save(session, i->second);
		}
	});
}

bool Eligible(not_null<const HistoryItem*> item) {
	return item->isRegular() && item->isHistoryEntry() && !item->out()
		&& !item->isEmpty() && !item->isSponsored() && !item->isEphemeral()
		&& !item->isScheduled() && !item->history()->peer->isSelf()
		&& !item->ttlDestroyAt() && !item->mediaDestroyAt()
		&& (!item->media() || !item->media()->ttlSeconds())
		&& item->allowsForward();
}

void Remove(Store &s, FullMsgId id) {
	const auto i = s.saved.find(id);
	if (i != s.saved.end()) {
		s.bytes -= int(i->second.encoded.size());
		s.saved.erase(i);
	}
}

} // namespace

bool Enabled(not_null<Main::Session*> session) {
	return Get(session.get()).enabled;
}

void SetEnabled(not_null<Main::Session*> session, bool on) {
	auto &s = Get(session.get());
	if (s.enabled == on) return;
	auto remove = std::vector<not_null<HistoryItem*>>();
	for (const auto id : s.live) {
		if (const auto item = session->data().message(id)) remove.push_back(item);
	}
	for (const auto &[id, record] : s.saved) {
		if (const auto item = session->data().message(id)) remove.push_back(item);
	}
	s = Store();
	s.enabled = on;
	Save(session.get(), s);
	// Remove only local copies. Never send a deletion request.
	if (!remove.empty()) {
		session->data().notifyItemsAboutToBeDestroyed(remove);
		for (const auto item : remove) item->destroy();
	}
}

bool Deleted(not_null<const HistoryItem*> item) {
	const auto i = Stores().find(&item->history()->session());
	return i != Stores().end() && i->second.enabled
		&& (i->second.saved.count(item->fullId()) || i->second.live.count(item->fullId()));
}

void Observe(not_null<HistoryItem*> item, const MTPMessage &message, bool fresh) {
	if (message.type() != mtpc_message) return;
	auto &s = Get(&item->history()->session());
	if (!s.enabled || !Eligible(item) || Deleted(item)) return;
	const auto &wire = message.c_message();
	if (peerFromMTP(wire.vpeer_id()) != item->history()->peer->id
		|| MsgId(wire.vid().v) != item->id || wire.vttl_period()) return;
	const auto id = item->fullId();
	if (!s.recent.count(id)) {
		s.queue.push_back(id);
		if (s.queue.size() > kRecent) {
			s.recent.erase(s.queue.front());
			s.queue.pop_front();
		}
	}
	s.recent.insert_or_assign(id, message);
	// Honour the user's auto-download limits and normal media cache policy.
	if (fresh && item->history()->peer->isUser() && item->media()) {
		if (const auto photo = item->media()->photo()) {
			photo->createMediaView()->automaticLoad(id, item.get());
		} else if (const auto doc = item->media()->document()
				; doc && (doc->isVideoFile() || doc->isVoiceMessage() || doc->isVideoMessage())) {
			doc->createMediaView()->automaticLoad(id, item.get());
		}
	}
}

bool Keep(not_null<HistoryItem*> item) {
	auto session = &item->history()->session();
	auto &s = Get(session);
	if (!s.enabled || !Eligible(item)) return false;
	const auto id = item->fullId();
	if (Deleted(item)) return true;
	const auto i = s.recent.find(id);
	if (i == s.recent.end()) {
		// Already on screen when the switch was enabled. No TL snapshot.
		s.live.insert(id);
		session->data().requestItemViewRefresh(item);
		return true;
	}
	auto buffer = mtpBuffer();
	i->second.write(buffer);
	const auto bytes = QByteArray(reinterpret_cast<const char*>(buffer.constData()),
		buffer.size() * sizeof(mtpPrime));
	if (bytes.size() > kMaxBytes) return false;
	while (s.saved.size() >= kLimit || s.bytes + bytes.size() > kMaxBytes) {
		const auto oldest = std::min_element(s.saved.begin(), s.saved.end(),
			[](const auto &a, const auto &b) {
				return a.second.message.c_message().vdate().v < b.second.message.c_message().vdate().v;
			});
		if (session->data().message(oldest->first)) s.live.insert(oldest->first);
		Remove(s, oldest->first);
	}
	s.saved.emplace(id, Record{ i->second, bytes });
	s.bytes += int(bytes.size());
	ScheduleSave(session, s);
	session->data().requestItemViewRefresh(item);
	item->invalidateChatListEntry();
	return true;
}

void Forget(not_null<HistoryItem*> item) {
	const auto session = &item->history()->session();
	const auto i = Stores().find(session);
	if (i == Stores().end()) return;
	auto &s = i->second;
	s.live.erase(item->fullId());
	if (s.saved.count(item->fullId())) {
		Remove(s, item->fullId());
		ScheduleSave(session, s);
	}
}

void Clear(not_null<History*> history) {
	const auto session = &history->session();
	auto &s = Get(session);
	for (auto i = s.live.begin(); i != s.live.end();) {
		if (i->peer == history->peer->id) i = s.live.erase(i);
		else ++i;
	}
	auto changed = false;
	for (auto i = s.saved.begin(); i != s.saved.end();) {
		const auto id = (i++)->first;
		if (id.peer == history->peer->id) {
			Remove(s, id);
			changed = true;
		}
	}
	if (changed) ScheduleSave(session, s);
}

std::vector<MTPMessage> InRange(not_null<History*> history, TimeId first, TimeId last) {
	auto result = std::vector<MTPMessage>();
	const auto &s = Get(&history->session());
	if (!s.enabled || !history->peer->allowsForwarding()) return result;
	const auto peer = history->peer->id;
	for (auto i = s.saved.lower_bound(FullMsgId(peer, MsgId(0)));
			i != s.saved.end() && i->first.peer == peer; ++i) {
		const auto date = i->second.message.c_message().vdate().v;
		if (date < first || date >= last) continue;
		const auto item = history->owner().message(i->first);
		if (!item || !item->mainView()) result.push_back(i->second.message);
	}
	return result;
}

} // namespace SandKept
