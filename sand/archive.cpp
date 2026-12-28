// Sandgram. GPL-3.0-or-later with OpenSSL exception.
#include "ui/effects/sand_archive.h"

#include "base/unixtime.h"
#include "data/data_document.h"
#include "data/data_document_media.h"
#include "data/data_file_origin.h"
#include "data/data_media_types.h"
#include "data/data_peer.h"
#include "data/data_photo_media.h"
#include "data/data_session.h"
#include "history/history.h"
#include "history/history_item.h"
#include "main/main_session.h"
#include "mainwidget.h"
#include "storage/storage_account.h"
#include "storage/file_download.h"
#include "ui/effects/sand.h"
#include "ui/painter.h"
#include "window/window_peer_menu.h"
#include "window/window_session_controller.h"

#include <QtCore/QDataStream>
#include <QtCore/QFile>
#include <QtCore/QSettings>
#include <QtCore/QTemporaryDir>
#include <QtGui/QPainterPath>
#include <QtWidgets/QApplication>
#include <map>
#include <deque>

namespace SandArchive {
namespace {

using Ui::Sand::Word;

QSettings Settings() {
	return QSettings(u"woyd"_q, u"Sandgram"_q);
}

int &Style() {
	static auto value = std::clamp(Settings().value(
		u"deliveryStyle"_q, 0).toInt(), 0, 6);
	return value;
}

QString Key(Main::Session *session) {
	return u"deleted/"_q + QString::number(session->uniqueId());
}

// Message metadata uses the account's encrypted storage. Attachments stay
// in Telegram's cache. Temporary files are used only for playback or sending.
constexpr auto kRecords = "sandgram.kept.v1";
struct MediaView {
	std::shared_ptr<Data::PhotoMedia> photo;
	std::shared_ptr<Data::DocumentMedia> document;
	std::unique_ptr<QTemporaryDir> video;
};

struct State {
	bool enabled = false;
	std::map<FullMsgId, MTPMessage> recent;
	std::deque<FullMsgId> order;
	std::map<FullMsgId, MTPMessage> kept;
	std::map<FullMsgId, MediaView> views;
	std::deque<FullMsgId> downloads;
	std::unique_ptr<QTemporaryDir> outgoing;
};

void Save(Main::Session *session, const State &state) {
	auto data = QByteArray();
	auto stream = QDataStream(&data, QIODevice::WriteOnly);
	for (const auto &[id, message] : state.kept) {
		auto buffer = mtpBuffer();
		message.write(buffer);
		stream << SerializePeerId(id.peer) << QByteArray(
			reinterpret_cast<const char*>(buffer.constData()),
			buffer.size() * sizeof(mtpPrime));
	}
	session->local().writePref<QByteArray>(kRecords, data);
}

void Load(Main::Session *session, State &state) {
	const auto data = session->local().readPref<QByteArray>(kRecords);
	auto stream = QDataStream(data);
	while (!stream.atEnd() && stream.status() == QDataStream::Ok) {
		auto peer = quint64();
		auto bytes = QByteArray();
		stream >> peer >> bytes;
		if (bytes.isEmpty() || bytes.size() % sizeof(mtpPrime)) {
			continue;
		}
		auto buffer = mtpBuffer();
		buffer.resize(bytes.size() / sizeof(mtpPrime));
		memcpy(buffer.data(), bytes.constData(), bytes.size());
		const mtpPrime *from = buffer.constData();
		const auto end = from + buffer.size();
		auto message = MTPMessage();
		if (message.read(from, end) && from == end && message.type() == mtpc_message) {
			const auto id = FullMsgId(DeserializePeerId(peer), IdFromMessage(message));
			state.kept.emplace(id, std::move(message));
		}
	}
}

State &Get(Main::Session *session) {
	static std::map<Main::Session*, State> states;
	const auto [i, added] = states.try_emplace(session);
	auto &state = i->second;
	if (added) {
		state.enabled = Settings().value(Key(session), false).toBool();
		session->lifetime().add([=] { states.erase(session); });
		Load(session, state);
	}
	return state;
}

bool Eligible(not_null<HistoryItem*> item) {
	return item->isRegular() && !item->history()->peer->isSelf()
		&& !item->isService() && !item->ttlDestroyAt()
		&& !item->forbidsSaving() && item->allowsForward();
}

void Prefetch(State &state, not_null<HistoryItem*> item) {
	const auto peer = item->history()->peer;
	const auto media = item->media();
	if (!media || !peer->isUser() || peer->isBot() || item->out()
		|| item->date() < base::unixtime::now() - 2 * 86400) {
		return;
	}
	const auto id = item->fullId();
	const auto photo = media->photo();
	const auto doc = media->document();
	if (!photo && (!doc || doc->forbidsFileSave()
		|| !(doc->isVoiceMessage() || doc->isVideoMessage()
			|| doc->isVideoFile() || doc->isAnimation())
		|| doc->size > (doc->isVoiceMessage() ? 5 : 50) * 1024 * 1024)) {
		return;
	}
	if (state.views.contains(id)) {
		return;
	}
	if (state.downloads.size() >= 12) {
		state.views.erase(state.downloads.front());
		state.downloads.pop_front();
	}
	state.downloads.push_back(id);
	auto &view = state.views[id];
	if (photo) {
		view.photo = photo->createMediaView();
		if (!view.photo->loaded() && !photo->loading(Data::PhotoSize::Large)) {
			photo->load(id);
		}
	} else {
		view.document = doc->createMediaView();
		if (!view.document->loaded(true) && !doc->loading()) {
			if (doc->size <= Storage::kMaxFileInMemory) {
				doc->save(id, QString());
			} else {
				view.video = std::make_unique<QTemporaryDir>();
				if (view.video->isValid()) {
					doc->save(id, view.video->filePath(u"video.mp4"_q));
				}
			}
		}
	}
}

} // namespace

bool Enabled(not_null<Main::Session*> session) {
	return Get(session.get()).enabled;
}

void Enable(not_null<Main::Session*> session, bool on) {
	auto &state = Get(session.get());
	state.enabled = on;
	Settings().setValue(Key(session.get()), on);
	if (!on) {
		state.recent.clear();
		state.order.clear();
		state.views.clear();
		state.downloads.clear();
	}
}

void Remember(not_null<HistoryItem*> item, const MTPMessage &message) {
	auto &state = Get(&item->history()->session());
	if (!state.enabled || message.type() != mtpc_message || !Eligible(item)
		|| IdFromMessage(message) != item->id) {
		return;
	}
	const auto id = item->fullId();
	if (state.kept.contains(id)) {
		return;
	}
	if (!state.recent.contains(id)) {
		if (state.order.size() >= 2048) {
			state.recent.erase(state.order.front());
			state.order.pop_front();
		}
		state.order.push_back(id);
	}
	state.recent.insert_or_assign(id, message);
	Prefetch(state, item);
}

bool Kept(not_null<HistoryItem*> item) {
	return Get(&item->history()->session()).kept.contains(item->fullId());
}

bool Deleted(not_null<HistoryItem*> item) {
	const auto session = &item->history()->session();
	auto &state = Get(session);
	const auto id = item->fullId();
	if (state.kept.contains(id)) {
		return true;
	}
	if (!state.enabled || !Eligible(item)) {
		return false;
	}
	const auto i = state.recent.find(id);
	if (i == state.recent.end()) {
		return false;
	}
	state.kept.emplace(id, i->second);
	Save(session, state);
	session->data().requestItemViewRefresh(item);
	return true;
}

bool Forget(not_null<HistoryItem*> item) {
	const auto session = &item->history()->session();
	auto &state = Get(session);
	const auto id = item->fullId();
	if (!state.kept.erase(id)) {
		return false;
	}
	state.views.erase(id);
	state.recent.erase(id);
	std::erase(state.order, id);
	std::erase(state.downloads, id);
	Save(session, state);
	return true;
}

void Clear(not_null<History*> history) {
	auto &state = Get(&history->session());
	const auto same = [&](const auto &entry) {
		return entry.first.peer == history->peer->id;
	};
	std::erase_if(state.recent, same);
	std::erase_if(state.views, same);
	const auto inChat = [&](FullMsgId id) { return id.peer == history->peer->id; };
	std::erase_if(state.order, inChat);
	std::erase_if(state.downloads, inChat);
	if (std::erase_if(state.kept, same)) {
		Save(&history->session(), state);
	}
}

QVector<MTPMessage> Merge(
		not_null<History*> history,
		const QVector<MTPMessage> &slice,
		bool older) {
	const auto &state = Get(&history->session());
	if (state.kept.empty()) {
		return slice;
	}
	auto result = slice;
	const auto peer = history->peer->id;
	const auto low = history->minMsgId();
	const auto high = history->maxMsgId();
	for (auto i = state.kept.lower_bound(FullMsgId(peer, 0));
			i != state.kept.end() && i->first.peer == peer; ++i) {
		const auto id = i->first.msg;
		if ((older && low && id >= low) || (!older && high && id <= high)) {
			continue;
		}
		if (!slice.isEmpty()) {
			if ((older || !high) && id < IdFromMessage(slice.back())) {
				continue;
			}
			if ((!older || (!low && !history->loadedAtBottom()))
				&& id > IdFromMessage(slice.front())) {
				continue;
			}
		}
		const auto pos = std::lower_bound(result.begin(), result.end(), id,
			[](const MTPMessage &message, MsgId value) {
				return IdFromMessage(message) > value;
			});
		if (pos == result.end() || IdFromMessage(*pos) != id) {
			result.insert(pos, i->second);
		}
	}
	return result;
}

QString Label() {
	return Word("deleted", "удалено");
}

void SendCopy(Window::SessionController *window, const HistoryItemsList &items) {
	if (!window) {
		return;
	}
	auto &state = Get(&window->session());
	auto paths = QStringList();
	auto texts = QStringList();
	auto missing = false;
	for (const auto item : items) {
		if (!Eligible(item)) {
			missing = true;
			continue;
		}
		const auto media = item->media();
		const auto photo = media ? media->photo() : nullptr;
		const auto doc = media ? media->document() : nullptr;
		const auto text = item->originalText().text;
		if (!text.isEmpty()) {
			texts.push_back(text);
		}
		if (!photo && !doc) {
			continue;
		}
		if (doc && doc->forbidsFileSave()) {
			missing = true;
			continue;
		}
		if (!state.outgoing) {
			state.outgoing = std::make_unique<QTemporaryDir>();
		}
		if (!state.outgoing->isValid()) {
			missing = true;
			continue;
		}
		const auto name = QString::number(item->history()->peer->id.value)
			+ '_' + QString::number(item->id.bare);
		const auto path = state.outgoing->filePath(name
			+ (photo ? u".jpg"_q : doc->isVoiceMessage() ? u".ogg"_q
				: doc->isVideoFile() || doc->isVideoMessage() ? u".mp4"_q : u".bin"_q));
		auto ok = false;
		if (photo) {
			const auto view = photo->createMediaView();
			ok = view->loaded() && view->saveToFile(path);
		} else {
			const auto view = doc->createMediaView();
			const auto bytes = view->bytes();
			if (!bytes.isEmpty()) {
				auto file = QFile(path);
				ok = file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
			} else if (const auto source = doc->filepath(true); !source.isEmpty()) {
				QFile::remove(path);
				ok = QFile::copy(source, path);
			}
		}
		if (ok) {
			paths.push_back(path);
		} else {
			missing = true;
		}
	}
	if (missing || (paths.empty() && texts.empty())) {
		window->showToast(Word("File unavailable on this device", "Файл не загружен на этом устройстве"));
	}
	if (!paths.empty() || !texts.empty()) {
		Window::ShowChooseRecipientBox(window, [=](not_null<Data::Thread*> thread) {
			const auto content = window->content();
			if (!texts.empty()
				&& !content->shareUrl(thread, QString(), texts.join(u"\n\n"_q))) {
				return false;
			}
			return paths.empty() || content->sendPaths(thread, paths);
		});
	}
}

QString Marks() {
	switch (Style()) {
	case 1: return u"♥  ♥♥"_q;
	case 2: return u"★  ★★"_q;
	case 3: return u"●  ●●"_q;
	case 4: return u"ϟ  ϟϟ"_q;
	case 5: return u"◆  ◆◆"_q;
	case 6: return u"✦  ✦✦"_q;
	default: return u"✓  ✓✓"_q;
	}
}

void Cycle() {
	Style() = (Style() + 1) % 7;
	Settings().setValue(u"deliveryStyle"_q, Style());
	for (const auto window : QApplication::topLevelWidgets()) {
		window->update();
	}
}

bool Paint(QPainter &p, QPoint point, int outer, bool unread, QColor color) {
	const auto mode = Style();
	auto path = QPainterPath();
	if (mode == 0) {
		path.moveTo(0., 4.2);
		path.lineTo(1.3, 2.9);
		path.lineTo(3., 4.7);
		path.lineTo(7., .7);
		path.lineTo(8.3, 2.);
		path.lineTo(3., 7.4);
		path.closeSubpath();
	} else if (mode == 1) {
		path.moveTo(4., 7.6);
		path.cubicTo(-4., 2., 2., -2., 4., 1.8);
		path.cubicTo(6., -2., 12., 2., 4., 7.6);
	} else if (mode == 2) {
		path.moveTo(4., 0.);
		path.lineTo(5.2, 2.7);
		path.lineTo(8., 3.);
		path.lineTo(6., 5.);
		path.lineTo(6.5, 8.);
		path.lineTo(4., 6.5);
		path.lineTo(1.5, 8.);
		path.lineTo(2., 5.);
		path.lineTo(0., 3.);
		path.lineTo(2.8, 2.7);
		path.closeSubpath();
	} else if (mode == 4) {
		path.moveTo(5., -.5);
		path.lineTo(.4, 4.7);
		path.lineTo(3.6, 4.7);
		path.lineTo(2.6, 8.6);
		path.lineTo(7.8, 3.);
		path.lineTo(4.5, 3.);
		path.closeSubpath();
	} else if (mode == 5) {
		path.moveTo(4., -.3);
		path.lineTo(8., 4.);
		path.lineTo(4., 8.3);
		path.lineTo(0., 4.);
		path.closeSubpath();
		path.moveTo(4., 2.8);
		path.lineTo(5.1, 4.);
		path.lineTo(4., 5.2);
		path.lineTo(2.9, 4.);
		path.closeSubpath();
	} else if (mode == 6) {
		path.moveTo(4., -.5);
		path.quadTo(4.7, 3.3, 8.5, 4.);
		path.quadTo(4.7, 4.7, 4., 8.5);
		path.quadTo(3.3, 4.7, -.5, 4.);
		path.quadTo(3.3, 3.3, 4., -.5);
	} else {
		path.addEllipse(QRectF(.6, .6, 6.8, 6.8));
	}
	p.save();
	p.setRenderHint(QPainter::Antialiasing);
	const auto unit = style::ConvertScale(11) / 8.;
	const auto center = style::rtlpoint(point + QPoint(style::ConvertScale(11),
		style::ConvertScale(10)), outer);
	p.translate(center);
	p.scale(unit, unit);
	p.fillPath(path.translated(unread ? -4. : -8.5, -4.), color);
	if (!unread) {
		p.fillPath(path.translated(.5, -4.), color);
	}
	p.restore();
	return true;
}

} // namespace SandArchive
