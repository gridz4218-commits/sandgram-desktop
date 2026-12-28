/*
Sandgram: own check marks, visible only in Sandgram. By woyd (@alacud).
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#include "ui/effects/sand_badges.h"

#include "api/api_common.h"
#include "boxes/peers/edit_participants_box.h"
#include "core/application.h"
#include "data/data_chat_participant_status.h"
#include "inline_bots/bot_attach_web_view.h"
#include "window/window_session_controller_link_info.h"
#include <QtCore/QSysInfo>
#include <QtGui/QClipboard>
#include <QtGui/QGuiApplication>
#include "ui/effects/sand_update.h"
#include "apiwrap.h"
#include "data/data_changes.h"
#include "data/data_channel.h"
#include "data/data_document.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "data/stickers/data_custom_emoji.h"
#include "data/stickers/data_stickers.h"
#include "data/stickers/data_stickers_set.h"
#include "history/history.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "ui/effects/sand.h"
#include "ui/layers/generic_box.h"
#include "ui/userpic_view.h"
#include "ui/text/text_custom_emoji.h"
#include "ui/widgets/fields/input_field.h"
#include "ui/widgets/labels.h"
#include "window/window_controller.h"
#include "window/window_session_controller.h"
#include "base/unixtime.h"
#include "base/timer.h"
#include "core/file_utilities.h"
#include "mainwindow.h"
#include "ui/effects/sand_marks.h"
#include "ui/effects/sand_over.h"
#include "ui/effects/sand_soft.h"
#include "ui/ui_utility.h"
#include "styles/style_boxes.h"
#include "styles/style_widgets.h"
#include "styles/style_layers.h"

#include <QtCore/QDate>
#include <QtCore/QDateTime>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QPointer>
#include <QtCore/QSettings>
#include <QtCore/QTimer>
#include <map>
#include <QtGui/QKeyEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
#include <QtGui/QWheelEvent>
#include <QtWidgets/QApplication>
#include <QtNetwork/QNetworkAccessManager>
#include <QtNetwork/QNetworkReply>
#include <QtNetwork/QNetworkRequest>

#ifdef Q_OS_WIN
#pragma comment(lib, "Dnsapi.lib") // Qt Network needs it here.
#endif

namespace SandBadges {
namespace {

constexpr auto kConfig = "https://raw.githubusercontent.com/"
	"sandgram-official/sandgram-desktop/main/badges.json";
constexpr auto kReleasePage = "https://github.com/"
	"sandgram-official/sandgram-desktop/actions/workflows/release.yml";
constexpr auto kPanelUsers = std::array{
	uint64(1441147724),
	uint64(7455532203),
	uint64(1400632244),
};
constexpr auto kOwner = "alacud";

// All the badges are messages of this public channel. The file on GitHub
// may name another one.
constexpr auto kChannel = "sandgram_badges";
// The number of this channel. A name may be lost and taken by somebody else,
// the number is given forever. The file on GitHub can not change it.
constexpr auto kChannelId = uint64(0);
constexpr auto kRefresh = 3 * 60 * 1000;
constexpr auto kPage = 100;
constexpr auto kPages = 20;
constexpr auto kTitleLimit = 40;
constexpr auto kMarks = 3; // For one person.

// All the badges of one person, the first one is the main.
using Entry = std::vector<Given>;
// People are kept by their numbers and channels by the whole peer id, in the
// messages a channel is "c" and its number, older versions skip them.
using List = base::flat_map<uint64, Entry>;

[[nodiscard]] uint64 KeyOf(not_null<const PeerData*> peer) {
	return (peer->isUser() || peer->isChannel()) ? peer->id.value : 0;
}

[[nodiscard]] PeerId PeerOf(uint64 key) {
	return PeerId(PeerIdHelper(key));
}

[[nodiscard]] QString KeyText(uint64 key) {
	const auto peer = PeerOf(key);
	return peerIsChannel(peer)
		? (u"c"_q + QString::number(peerToChannel(peer).bare))
		: QString::number(key);
}

[[nodiscard]] uint64 ParseKey(const QString &text) {
	constexpr auto kLimit = uint64(1) << 47;
	const auto channel = text.startsWith('c') || text.startsWith(u"-100"_q);
	const auto id = (!channel
		? text
		: text.startsWith('c')
		? text.mid(1)
		: text.mid(4)).toULongLong();
	return (!id || id >= kLimit)
		? 0
		: channel
		? peerFromChannel(ChannelId(id)).value
		: id;
}

// One message of the channel. A line below the first one has the date when
// the badge ends and who has given it.
struct Record {
	int id = 0;
	TimeId date = 0;
	QString text;
};

struct Loader {
	base::weak_ptr<Main::Session> session;
	QString username;
	ChannelData *channel = nullptr;
	std::vector<Record> records; // From new to old.
};

[[nodiscard]] QSettings Stored() {
	return QSettings(u"woyd"_q, u"Sandgram"_q);
}

[[nodiscard]] QString Meta(const QString &text, QChar sign) {
	const auto lines = text.trimmed().split('\n');
	for (const auto &part : lines.mid(1).join(' ').split(' ')) {
		if (part.startsWith(sign)) {
			return part.mid(1);
		}
	}
	return QString();
}

// The words of a person can not look like the service marks of a message.
[[nodiscard]] QString Clean(const QString &title) {
	auto result = title.simplified();
	result.remove('^').remove('~');
	return result.simplified().left(kTitleLimit);
}

// "* user" and a line "mark date title" for every badge.
[[nodiscard]] QString Write(uint64 key, const Entry &entry) {
	auto result = u"* "_q + KeyText(key);
	for (const auto &given : entry) {
		result += '\n'
			+ QString::number(given.mark)
			+ ' '
			+ (given.till.isValid()
				? given.till.toString(u"yyyyMMdd"_q)
				: u"-"_q)
			+ ' '
			+ Clean(given.title);
	}
	return result;
}

[[nodiscard]] Entry Read(const QString &text) {
	auto result = Entry();
	const auto lines = text.trimmed().split('\n');
	for (const auto &line : lines.mid(1)) {
		const auto parts = line.split(' ', Qt::SkipEmptyParts);
		const auto mark = (parts.size() > 1) ? parts[0].toULongLong() : 0;
		if (!mark || result.size() == kMarks) {
			continue;
		}
		result.push_back({
			.mark = SandMarks::Known(mark),
			.title = QStringList(parts.mid(2)).join(' ').left(kTitleLimit),
			.till = QDate::fromString(parts[1], u"yyyyMMdd"_q),
		});
	}
	return result;
}

// "* user" gives badges, "- user" takes them back, "+ user mark title" is
// one badge from the versions before 0.13.
void Apply(List &list, const QString &text) {
	const auto parts = text.trimmed().section('\n', 0, 0).split(
		' ',
		Qt::SkipEmptyParts);
	if (parts.size() < 2) {
		return;
	}
	const auto key = ParseKey(parts[1]);
	if (!key) {
		return;
	} else if (parts[0] == u"-"_q) {
		list.remove(key);
	} else if (parts[0] == u"*"_q) {
		if (auto entry = Read(text); !entry.empty()) {
			list[key] = std::move(entry);
		} else {
			list.remove(key);
		}
	} else if (parts[0] == u"+"_q && parts.size() > 2) {
		if (const auto mark = parts[2].toULongLong()) {
			list[key] = Entry{ Given{
				.mark = SandMarks::Known(mark),
				.title = QStringList(parts.mid(3)).join(' ').left(kTitleLimit),
				.till = QDate::fromString(Meta(text, '~'), u"yyyyMMdd"_q),
			} };
		}
	}
}

[[nodiscard]] bool Demo() {
	static const auto Result = !qEnvironmentVariableIsEmpty("SANDGRAM_DEMO");
	return Result;
}

// The author has the badge even without the channel.
[[nodiscard]] bool Author(not_null<const UserData*> user) {
	static const auto Demo = !qEnvironmentVariableIsEmpty("SANDGRAM_DEMO");
	if (Demo) {
		const auto id = peerToUser(user->id).bare;
		return (id == 1000) || (id == 1002);
	}
	static const auto Owner = QString::fromLatin1(kOwner);
	const auto name = user->username();
	return (name.size() == Owner.size())
		&& !name.compare(Owner, Qt::CaseInsensitive);
}

[[nodiscard]] List &Current() {
	static auto Result = [] {
		// The last known list works without the network.
		auto result = List();
		const auto lines = Stored().value(u"badges"_q).toStringList();
		for (const auto &line : lines) {
			Apply(result, line);
		}
		return result;
	}();
	return Result;
}

// Badges from the file on GitHub, they work without the channel.
[[nodiscard]] List &Fixed() {
	static auto Result = List();
	return Result;
}

// People who get a new version before the others.
[[nodiscard]] base::flat_set<uint64> &Testers() {
	static auto Result = base::flat_set<uint64>();
	return Result;
}

// Everything that was done in the panel, from new to old.
[[nodiscard]] std::vector<Record> &Journal() {
	static auto Result = std::vector<Record>();
	return Result;
}

[[nodiscard]] bool Ended(const Given &given) {
	return given.till.isValid() && (given.till < QDate::currentDate());
}

[[nodiscard]] uint64 &Trusted() {
	static auto Result = uint64(0);
	return Result;
}

// The file on GitHub names the channel, so it is really the own one.
[[nodiscard]] bool &Confirmed() {
	static auto Result = false;
	return Result;
}

// Something was changed, an open panel is painted again.
[[nodiscard]] rpl::event_stream<> &Changes() {
	static auto Result = rpl::event_stream<>();
	return Result;
}

// Given before the channel was connected, they wait for it.
[[nodiscard]] QStringList Pending() {
	return Stored().value(u"badgesPending"_q).toStringList();
}

[[nodiscard]] List WithPending(List list) {
	for (const auto &line : Pending()) {
		Apply(list, line);
	}
	return list;
}

[[nodiscard]] std::vector<std::unique_ptr<Loader>> &Loaders() {
	static auto Result = std::vector<std::unique_ptr<Loader>>();
	return Result;
}

[[nodiscard]] Loader *LoaderFor(not_null<Main::Session*> session) {
	for (const auto &loader : Loaders()) {
		if (loader->session.get() == session) {
			return loader.get();
		}
	}
	return nullptr;
}

void Notify(uint64 key) {
	for (const auto &loader : Loaders()) {
		if (const auto session = loader->session.get()) {
			if (const auto peer = session->data().peerLoaded(PeerOf(key))) {
				session->changes().peerUpdated(
					peer,
					Data::PeerUpdate::Flag::EmojiStatus);
				if (const auto history = session->data().historyLoaded(peer)) {
					history->updateChatListEntry();
				}
			}
		}
	}
}

void Replace(List &&now) {
	auto &list = Current();
	if (list == now) {
		return;
	}
	const auto was = std::exchange(list, std::move(now));
	auto lines = QStringList();
	for (const auto &[id, entry] : list) {
		lines.push_back(Write(id, entry));
	}
	Stored().setValue(u"badges"_q, lines);
	for (const auto &[id, entry] : was) {
		const auto i = list.find(id);
		if (i == end(list) || !(i->second == entry)) {
			Notify(id);
		}
	}
	for (const auto &[id, entry] : list) {
		if (!was.contains(id)) {
			Notify(id);
		}
	}
	Changes().fire({});
}

// "! text" is a message for everyone, it is shown once.
void Announce(not_null<Main::Session*> session, const Record &record) {
	constexpr auto kFresh = 14 * 86400;
	const auto text = record.text.trimmed().mid(1).trimmed();
	const auto seen = Stored().value(u"announceSeen"_q).toInt();
	if (record.id <= seen) {
		return;
	}
	const auto old = (QDateTime::currentSecsSinceEpoch() - record.date)
		> kFresh;
	if (text.isEmpty() || old) {
		Stored().setValue(u"announceSeen"_q, record.id);
		return;
	}
	for (const auto &window : session->windows()) {
		Stored().setValue(u"announceSeen"_q, record.id);
		window->show(Box([=](not_null<Ui::GenericBox*> box) {
			box->setTitle(rpl::single(u"Sandgram"_q));
			box->addRow(object_ptr<Ui::FlatLabel>(
				box,
				text.left(1000),
				st::boxLabel));
			box->addButton(
				rpl::single(Ui::Sand::Word("Got it", "Понятно")),
				[=] { box->closeBox(); });
		}));
		break;
	}
}

// "t+ user" and "t- user" change the list of testers.
void ApplyTester(base::flat_set<uint64> &list, const QString &text) {
	const auto parts = text.trimmed().section('\n', 0, 0).split(
		' ',
		Qt::SkipEmptyParts);
	const auto user = (parts.size() > 1) ? parts[1].toULongLong() : 0;
	if (!user) {
		return;
	} else if (parts[0] == u"t+"_q) {
		list.emplace(user);
	} else if (parts[0] == u"t-"_q) {
		list.remove(user);
	}
}

void ApplyRecords(
		not_null<Main::Session*> session,
		std::vector<Record> &&records) {
	if (!Confirmed()) {
		// Anybody could take the name of the channel before the author, so
		// these things work only when the file on GitHub names it.
		Journal() = std::move(records);
		Changes().fire({});
		return;
	}
	auto testers = base::flat_set<uint64>();
	for (auto i = records.rbegin(); i != records.rend(); ++i) {
		ApplyTester(testers, i->text);
	}
	Testers() = std::move(testers);
	SandUpdate::SetTester(Testers().contains(
		uint64(peerToUser(session->userPeerId()).bare)));
	const auto news = ranges::find_if(records, [](const Record &record) {
		return record.text.trimmed().startsWith('!');
	});
	if (news != end(records)) {
		Announce(session, *news);
	}
	Journal() = std::move(records);
	Changes().fire({});
}

void RequestPage(not_null<Main::Session*> session, int offset, int page) {
	const auto loader = LoaderFor(session);
	if (!loader || !loader->channel) {
		return;
	}
	const auto finish = [=] {
		if (const auto loader = LoaderFor(session)) {
			auto list = Fixed();
			auto records = base::take(loader->records);
			for (auto i = records.rbegin(); i != records.rend(); ++i) {
				Apply(list, i->text);
			}
			Replace(WithPending(std::move(list)));
			ApplyRecords(session, std::move(records));
		}
	};
	session->api().request(MTPmessages_GetHistory(
		loader->channel->input(),
		MTP_int(offset),
		MTP_int(0), // offset_date
		MTP_int(0), // add_offset
		MTP_int(kPage),
		MTP_int(0), // max_id
		MTP_int(0), // min_id
		MTP_long(0) // hash
	)).done([=](const MTPmessages_Messages &result) {
		const auto loader = LoaderFor(session);
		if (!loader) {
			return;
		}
		auto count = 0;
		auto last = 0;
		result.match([](const MTPDmessages_messagesNotModified &) {
		}, [&](const auto &data) {
			for (const auto &message : data.vmessages().v) {
				++count;
				message.match([&](const MTPDmessage &data) {
					last = data.vid().v;
					loader->records.push_back({
						.id = data.vid().v,
						.date = data.vdate().v,
						.text = qs(data.vmessage()),
					});
				}, [&](const auto &data) {
					last = data.vid().v;
				});
			}
		});
		if (count >= kPage && last > 1 && page + 1 < kPages) {
			RequestPage(session, last, page + 1);
		} else {
			finish();
		}
	}).send();
}

// Everything that was given without the channel goes there by itself.
void SendWaiting(not_null<Main::Session*> session) {
	const auto loader = LoaderFor(session);
	const auto waiting = Pending();
	if (waiting.isEmpty()
		|| !loader
		|| !loader->channel
		|| !loader->channel->canPostMessages()) {
		return;
	}
	Stored().remove(u"badgesPending"_q);
	const auto history = session->data().history(loader->channel);
	for (const auto &line : waiting) {
		auto message = Api::MessageToSend(Api::SendAction(history));
		message.textWithTags = { line };
		session->api().sendMessage(std::move(message));
	}
}

void Resolve(not_null<Main::Session*> session, const QString &username) {
	const auto loader = LoaderFor(session);
	if (!loader || username.isEmpty()) {
		return;
	}
	if (loader->channel && loader->username == username) {
		loader->records.clear();
		SendWaiting(session);
		RequestPage(session, 0, 0);
		return;
	}
	loader->username = username;
	using Flag = MTPcontacts_ResolveUsername::Flag;
	session->api().request(MTPcontacts_ResolveUsername(
		MTP_flags(Flag()),
		MTP_string(username),
		MTP_string()
	)).done([=](const MTPcontacts_ResolvedPeer &result) {
		const auto &data = result.data();
		session->data().processUsers(data.vusers());
		session->data().processChats(data.vchats());
		const auto loader = LoaderFor(session);
		const auto id = peerFromMTP(data.vpeer());
		const auto peer = id ? session->data().peerLoaded(id) : nullptr;
		const auto channel = peer ? peer->asChannel() : nullptr;
		// In a group anybody could write, so only a channel is good.
		// And only that one, if the file on GitHub knows its number.
		if (!loader
			|| !channel
			|| !channel->isBroadcast()
			|| (kChannelId
				&& kChannelId != peerToChannel(channel->id).bare)
			|| (Trusted()
				&& Trusted() != peerToChannel(channel->id).bare)) {
			Replace(WithPending(Fixed()));
			return;
		}
		loader->channel = channel;
		loader->records.clear();
		SendWaiting(session);
		RequestPage(session, 0, 0);
	}).fail([=] {
		// Nobody has made the channel yet.
		Replace(WithPending(Fixed()));
	}).send();
}

void Refresh(not_null<Main::Session*> session) {
	static const auto Network = new QNetworkAccessManager(
		QCoreApplication::instance());
	const auto weak = base::make_weak(session);
	auto request = QNetworkRequest(QUrl(QString::fromLatin1(kConfig)));
	request.setTransferTimeout(15000);
	const auto reply = Network->get(request);
	QObject::connect(reply, &QNetworkReply::finished, reply, [=] {
		reply->deleteLater();
		if (reply->error() != QNetworkReply::NoError) {
			if (!Confirmed()) {
				// Started before the network, so not in a quarter of an hour.
				QTimer::singleShot(
					60 * 1000,
					QCoreApplication::instance(),
					[=] {
						if (const auto strong = weak.get()) {
							Refresh(strong);
						}
					});
			}
			return;
		}
		const auto root = QJsonDocument::fromJson(
			reply->read(64 * 1024)).object();
		auto fixed = List();
		for (const auto &value : root.value(u"list"_q).toArray()) {
			Apply(fixed, value.toString());
		}
		Fixed() = std::move(fixed);
		const auto channel = root.value(u"channel"_q).toString();
		Confirmed() = !channel.isEmpty();
		Trusted() = root.value(u"id"_q).toString().toULongLong();
		if (const auto strong = weak.get()) {
			Resolve(strong, channel.isEmpty()
				? QString::fromLatin1(kChannel)
				: channel);
		}
	});
}

void Repeat(not_null<Main::Session*> session) {
	const auto weak = base::make_weak(session);
	QTimer::singleShot(kRefresh, QCoreApplication::instance(), [=] {
		if (const auto strong = weak.get()) {
			Refresh(strong);
			Repeat(strong);
		}
	});
}

[[nodiscard]] QString PackName(QString text) {
	text = text.trimmed();
	const auto slash = text.lastIndexOf('/');
	text = (slash >= 0) ? text.mid(slash + 1) : text;
	const auto query = text.indexOf('?');
	return (query >= 0) ? text.left(query) : text;
}

void Post(
		not_null<Window::SessionController*> controller,
		const QString &text) {
	const auto session = &controller->session();
	const auto loader = LoaderFor(session);
	if (!loader || !loader->channel) {
		// Works here at once, the others will see it with the channel.
		auto pending = Pending();
		pending.push_back(text);
		Stored().setValue(u"badgesPending"_q, pending);
		auto list = Current();
		Apply(list, text);
		Replace(std::move(list));
		Changes().fire({});
		controller->showToast(Ui::Sand::Word(
			"Saved. It goes to everyone as soon as Telegram connects.",
			"Сохранил. Уйдёт всем, как только подключится Telegram."));
		return;
	} else if (!loader->channel->canPostMessages()) {
		controller->showToast(
			u"Нужны права админа в канале @%1."_q.arg(loader->username));
		return;
	}
	const auto history = session->data().history(loader->channel);
	auto message = Api::MessageToSend(Api::SendAction(history));
	message.textWithTags = { text };
	session->api().sendMessage(std::move(message));
	auto list = Current();
	Apply(list, text);
	Replace(std::move(list));
	ApplyTester(Testers(), text);
	auto &journal = Journal();
	journal.insert(begin(journal), Record{
		.date = TimeId(QDateTime::currentSecsSinceEpoch()),
		.text = text,
	});
	Changes().fire({});
}

// The second line of a message: till what day and who has given it.
[[nodiscard]] QString MetaLine(
		not_null<Main::Session*> session,
		QDate till = QDate()) {
	return u"\n"_q
		+ (till.isValid()
			? (u"~"_q + till.toString(u"yyyyMMdd"_q) + ' ')
			: QString())
		+ u"^"_q
		+ QString::number(peerToUser(session->userPeerId()).bare);
}

[[nodiscard]] int Px(int value) {
	return style::ConvertScale(value);
}

[[nodiscard]] QFont PanelFont(int size, bool bold) {
	auto result = (bold ? st::semiboldFont : st::normalFont)->f;
	result.setPixelSize(Px(size));
	return result;
}

enum class Glyph {
	Home,
	Badge,
	Bell,
	Pulse,
	Download,
	Person,
	Journal,
	Search,
	Plus,
	Close,
	Back,
};

// Thin rounded lines, the whole picture is 24 x 24.
[[nodiscard]] QPainterPath GlyphPath(Glyph glyph) {
	auto r = QPainterPath();
	const auto line = [&](std::initializer_list<QPointF> points) {
		auto first = true;
		for (const auto &point : points) {
			if (first) {
				r.moveTo(point);
			} else {
				r.lineTo(point);
			}
			first = false;
		}
	};
	switch (glyph) {
	case Glyph::Home:
		line({ { 9.5, 20 }, { 5, 20 }, { 5, 10.5 }, { 12, 4 }, { 19, 10.5 },
			{ 19, 20 }, { 14.5, 20 }, { 14.5, 14 }, { 9.5, 14 }, { 9.5, 20 } });
		break;
	case Glyph::Badge: {
		constexpr auto kSteps = 96;
		for (auto i = 0; i <= kSteps; ++i) {
			const auto angle = i * 6.283185307 / kSteps;
			const auto away = 8.2 + 0.75 * std::cos(angle * 10.);
			const auto point = QPointF(
				12. + std::cos(angle) * away,
				12. + std::sin(angle) * away);
			if (i) {
				r.lineTo(point);
			} else {
				r.moveTo(point);
			}
		}
		line({ { 8.8, 12.3 }, { 11.1, 14.6 }, { 15.4, 9.9 } });
	} break;
	case Glyph::Bell:
		r.moveTo(4.5, 17);
		r.lineTo(6, 15);
		r.lineTo(6, 10.5);
		r.cubicTo(6, 2.6, 18, 2.6, 18, 10.5);
		r.lineTo(18, 15);
		r.lineTo(19.5, 17);
		r.closeSubpath();
		r.moveTo(9.8, 20);
		r.cubicTo(10.6, 21.2, 13.4, 21.2, 14.2, 20);
		break;
	case Glyph::Pulse:
		line({ { 3, 12.5 }, { 7, 12.5 }, { 10, 5.5 }, { 14, 18.5 },
			{ 16.8, 12.5 }, { 21, 12.5 } });
		break;
	case Glyph::Download:
		line({ { 12, 4 }, { 12, 15.5 } });
		line({ { 7.5, 11 }, { 12, 15.5 }, { 16.5, 11 } });
		line({ { 5, 20 }, { 19, 20 } });
		break;
	case Glyph::Person:
		r.addEllipse(QPointF(12, 8), 4, 4);
		r.moveTo(4.8, 20);
		r.cubicTo(5.6, 12.6, 18.4, 12.6, 19.2, 20);
		break;
	case Glyph::Journal:
		r.addRoundedRect(QRectF(5, 3.5, 14, 17), 2.4, 2.4);
		line({ { 8.6, 8 }, { 15.4, 8 } });
		line({ { 8.6, 12 }, { 15.4, 12 } });
		line({ { 8.6, 16 }, { 12.4, 16 } });
		break;
	case Glyph::Search:
		r.addEllipse(QPointF(10.5, 10.5), 6, 6);
		line({ { 15, 15 }, { 20, 20 } });
		break;
	case Glyph::Plus:
		line({ { 12, 5.5 }, { 12, 18.5 } });
		line({ { 5.5, 12 }, { 18.5, 12 } });
		break;
	case Glyph::Close:
		line({ { 7, 7 }, { 17, 17 } });
		line({ { 17, 7 }, { 7, 17 } });
		break;
	case Glyph::Back:
		line({ { 14.5, 5.5 }, { 8, 12 }, { 14.5, 18.5 } });
		break;
	}
	return r;
}

void PaintGlyph(QPainter &p, QRectF rect, Glyph glyph, const QColor &color) {
	p.save();
	p.setRenderHint(QPainter::Antialiasing);
	auto pen = QPen(color);
	pen.setWidthF(1.7);
	pen.setCapStyle(Qt::RoundCap);
	pen.setJoinStyle(Qt::RoundJoin);
	p.setPen(pen);
	p.setBrush(Qt::NoBrush);
	p.translate(rect.topLeft());
	p.scale(rect.width() / 24., rect.height() / 24.);
	p.drawPath(GlyphPath(glyph));
	p.restore();
}

[[nodiscard]] QString NameOf(not_null<Main::Session*> session, uint64 key) {
	const auto peer = key ? session->data().peerLoaded(PeerOf(key)) : nullptr;
	if (peer && !peer->name().isEmpty()) {
		return peer->name();
	}
	return !key
		? QString()
		: peerIsChannel(PeerOf(key))
		? (u"-100"_q + KeyText(key).mid(1))
		: QString::number(key);
}

// "5 min" for the last hour, then the time, then the day.
[[nodiscard]] QString When(TimeId date) {
	using Ui::Sand::Word;
	if (!date) {
		return QString();
	}
	const auto moment = QDateTime::fromSecsSinceEpoch(date);
	const auto passed = QDateTime::currentSecsSinceEpoch() - date;
	const auto days = moment.date().daysTo(QDate::currentDate());
	return (passed < 3600)
		? Word("%1 min", "%1 мин").arg(std::max(int(passed / 60), 1))
		: !days
		? moment.toString(u"HH:mm"_q)
		: (days == 1)
		? Word("yesterday", "вчера")
		: moment.toString(u"dd.MM.yy"_q);
}

struct Event {
	QString text;
	QString by;
	TimeId date = 0;
};

[[nodiscard]] Event ParseEvent(
		not_null<Main::Session*> session,
		const Record &record) {
	using Ui::Sand::Word;
	const auto parts = record.text.trimmed().section('\n', 0, 0).split(
		' ',
		Qt::SkipEmptyParts);
	if (parts.isEmpty()) {
		return {};
	}
	const auto who = NameOf(
		session,
		(parts.size() > 1) ? ParseKey(parts[1]) : 0);
	const auto what = (parts[0] == u"+"_q || parts[0] == u"*"_q)
		? (Word("Badge: ", "Галочка: ") + who)
		: (parts[0] == u"-"_q)
		? (Word("Badge taken: ", "Забрали галочку: ") + who)
		: (parts[0] == u"t+"_q)
		? (Word("New tester: ", "Новый тестер: ") + who)
		: (parts[0] == u"t-"_q)
		? (Word("Not a tester: ", "Больше не тестер: ") + who)
		: parts[0].startsWith('!')
		? (Word("For everyone: ", "Всем: ")
			+ record.text.trimmed().mid(1).simplified().left(200))
		: QString();
	return {
		.text = what,
		.by = parts[0].startsWith('!')
			? QString()
			: NameOf(session, Meta(record.text, '^').toULongLong()),
		.date = record.date,
	};
}

[[nodiscard]] QStringList ClosedBugs() {
	return Stored().value(u"bugsClosed"_q).toStringList();
}

// The panel of the author: one window with sections, everything is painted,
// only the fields are real widgets.
class Desk final : public Ui::RpWidget {
public:
	Desk(QWidget *parent, not_null<Window::SessionController*> controller);

	void hideAnimated();

protected:
	void paintEvent(QPaintEvent *e) override;
	void mousePressEvent(QMouseEvent *e) override;
	void mouseMoveEvent(QMouseEvent *e) override;
	void mouseReleaseEvent(QMouseEvent *e) override;
	void wheelEvent(QWheelEvent *e) override;
	void keyPressEvent(QKeyEvent *e) override;
	void leaveEventHook(QEvent *e) override;

private:
	enum class Page {
		Home,
		Marks,
		Everyone,
		Bugs,
		Versions,
		Team,
		Journal,
	};
	struct Hit {
		QRect rect;
		int key = 0;
		Fn<void()> callback;
	};
	struct Photo {
		Ui::PeerUserpicView view;
		QImage image;
		int size = 0;
	};
	struct Bug {
		not_null<PeerData*> peer;
		MsgId id = 0;
		TimeId date = 0;
		QString text;
	};
	static constexpr auto kList = 100000; // Keys of the rows.
	static constexpr auto kPress = 1000000;

	// Places.
	[[nodiscard]] QRect window() const;
	[[nodiscard]] int column() const;
	[[nodiscard]] QRect content() const; // Without the title.
	[[nodiscard]] bool narrow() const;
	[[nodiscard]] QRect listRect() const; // Of the badges and testers.
	[[nodiscard]] QRect cardRect() const;
	[[nodiscard]] QRect searchRect() const;
	void place();

	// Painting. The places for the mouse are collected on the way.
	void hit(QRect rect, int key, Fn<void()> callback);
	[[nodiscard]] double over(int key);
	[[nodiscard]] double down(int key);
	void button(
		QPainter &p,
		QRect rect,
		const QString &text,
		bool main,
		int key,
		Fn<void()> callback);
	[[nodiscard]] int buttonWidth(const QString &text) const;
	void label(
		QPainter &p,
		QRect rect,
		const QString &text,
		int size,
		bool bold,
		QColor color,
		Qt::Alignment align = Qt::AlignLeft | Qt::AlignVCenter);
	void photo(QPainter &p, QRect rect, uint64 key);
	void nameWithMark(
		QPainter &p,
		QRect rect,
		uint64 key,
		const Entry &entry,
		int size,
		bool center);
	void empty(QPainter &p, QRect rect, const QString &text);
	void paintColumn(QPainter &p);
	void paintHome(QPainter &p, QRect rect);
	void paintChart(QPainter &p, QRect rect);
	void paintMarks(QPainter &p);
	void paintCard(QPainter &p);
	void paintEveryone(QPainter &p, QRect rect);
	void paintBugs(QPainter &p, QRect rect);
	void paintVersions(QPainter &p, QRect rect);
	void paintTeam(QPainter &p);
	void paintJournal(QPainter &p, QRect rect, bool announces);
	void paintSearch(QPainter &p);
	// The rows that are seen now, the rest is not painted.
	void rows(
		QPainter &p,
		QRect rect,
		int count,
		int step,
		Fn<void(int, QRect)> paint);

	// Actions.
	void open(Page page);
	void choose(uint64 key);
	void loadAdmins();
	void setAdmin(uint64 key, bool admin);
	void press(DocumentId id);
	void showCaption();
	void saveChosen();
	void takeChosen();
	void sendAll();
	void search();
	void loadBugs();
	void showBug(const Bug &bug);
	void closeBug(const Bug &bug);
	void helpers();
	void refreshRows();
	void scrollBy(int delta, bool smooth);
	[[nodiscard]] int scrollMax() const;
	[[nodiscard]] bool connected() const;
	[[nodiscard]] bool allowed() const;
	[[nodiscard]] int newBugs() const;

	const not_null<Window::SessionController*> _controller;
	const not_null<Main::Session*> _session;
	Ui::InputField *_search = nullptr;
	Ui::InputField *_caption = nullptr;
	Ui::InputField *_text = nullptr;
	Page _page = Page::Home;

	std::vector<Hit> _hits;
	QRect _hitClip;
	int _over = 0;
	int _down = 0;
	Ui::Sand::Soft _soft;

	std::map<uint64, Photo> _photos;
	QString _query;
	SandOver::Below _below{ this };
	std::vector<uint64> _given; // The rows of the list.
	base::flat_map<uint64, bool> _admins; // True for the owner.
	uint64 _sureAdmin = 0;
	mtpRequestId _adminsRequest = 0;
	std::vector<uint64> _found; // People and channels from the search.
	base::Timer _searchTimer;
	mtpRequestId _searchRequest = 0;

	uint64 _chosen = 0;
	Entry _set; // Chosen in the card, not saved yet.
	int _now = -1; // The caption and the term belong to this one.

	std::vector<Bug> _bugs;
	bool _bugsLoading = false;
	std::vector<SandUpdate::Release> _releases;
	bool _releasesLoading = true;
	bool _sure = false;

	int _scroll = 0;
	int _scrollTo = 0;
	int _full = 0; // The height of all the rows.
	QRect _rowsRect;
	Ui::Animations::Simple _scrolling;
	Ui::Animations::Simple _appear;
	Ui::Animations::Simple _turn;
	bool _hiding = false;

};

Desk::Desk(
	QWidget *parent,
	not_null<Window::SessionController*> controller)
: RpWidget(parent)
, _controller(controller)
, _session(&controller->session())
, _soft([=](int key) {
	key %= kPress;
	for (const auto &one : _hits) {
		if (one.key == key) {
			update(one.rect.marginsAdded({ Px(3), Px(3), Px(3), Px(3) }));
		}
	}
})
, _searchTimer([=] { search(); }) {
	using Ui::Sand::Word;
	setFocusPolicy(Qt::StrongFocus);
	setMouseTracking(true);
	setAccessibleName(Word("Admin panel", "Админ-панель"));
	SandOver::Cover(this);
	hide();
	setGeometry(parent->rect());
	_below.take();

	const auto field = [&](const QString &text, bool lines = false) {
		const auto result = lines
			? Ui::CreateChild<Ui::InputField>(
				this,
				st::defaultMultiSelectSearchField,
				Ui::InputField::Mode::MultiLine,
				rpl::single(text))
			: Ui::CreateChild<Ui::InputField>(
				this,
				st::defaultMultiSelectSearchField,
				rpl::single(text));
		result->hide();
		result->cancelled() | rpl::on_next([=] {
			if (result == _search && !_search->getLastText().isEmpty()) {
				_search->setText(QString());
				search();
			} else {
				hideAnimated();
			}
		}, result->lifetime());
		return result;
	};
	_search = field(Word(
		"Name, @username, link or ID",
		"Имя, @имя, ссылка или ID"));
	_caption = field(Word("Caption", "Подпись"));
	_caption->setMaxLength(kTitleLimit);
	_text = field(Word("Text for everyone", "Текст для всех"), true);
	_text->setMaxLength(1000);
	_text->setMaxHeight(Px(124));

	_search->changes() | rpl::on_next([=] {
		_query = _search->getLastText().trimmed();
		refreshRows();
		_searchTimer.callOnce(350);
	}, lifetime());
	_search->submits() | rpl::on_next([=] {
		if (_page == Page::Marks && !(_given.empty() && _found.empty())) {
			choose(_given.empty() ? _found.front() : _given.front());
		}
	}, lifetime());
	_caption->changes() | rpl::on_next([=] {
		if (_now >= 0 && _now < int(_set.size())) {
			_set[_now].title = Clean(_caption->getLastText());
		}
		update(cardRect());
	}, lifetime());
	_caption->submits() | rpl::on_next([=] { saveChosen(); }, lifetime());
	_text->changes() | rpl::on_next([=] {
		_sure = false;
		update(window());
	}, lifetime());

	static_cast<Ui::RpWidget*>(parent)->sizeValue(
	) | rpl::on_next([=](QSize size) {
		if (this->size() != size) {
			_below.forget();
		}
		setGeometry(QRect(QPoint(), size));
		place();
	}, lifetime());
	Changes().events() | rpl::on_next([=] {
		refreshRows();
	}, lifetime());
	_session->downloaderTaskFinished() | rpl::on_next([=] {
		// Photos that were not loaded are painted again.
		auto changed = false;
		for (auto &[key, photo] : _photos) {
			const auto peer = _session->data().peerLoaded(PeerOf(key));
			if (peer && peer->hasUserpic() && !photo.image.isNull()) {
				photo.image = QImage();
				changed = true;
			}
		}
		if (changed) {
			update(window());
		}
	}, lifetime());

	SandUpdate::Downloads(crl::guard(this, [=](
			std::vector<SandUpdate::Release> list) {
		_releases = std::move(list);
		_releasesLoading = false;
		if (_releases.empty()
			&& !qEnvironmentVariableIsEmpty("SANDGRAM_DEMO")) {
			// Invented numbers for the pictures, there is no network.
			const auto now = TimeId(QDateTime::currentSecsSinceEpoch());
			_releases = {
				{ u"v0.11"_q, 12, now - 3600 * 5 },
				{ u"v0.10"_q, 25, now - 86400 },
				{ u"v0.09"_q, 18, now - 86400 * 2 },
				{ u"v0.08"_q, 14, now - 86400 * 3 },
				{ u"v0.07"_q, 10, now - 86400 * 5 },
				{ u"v0.06"_q, 6, now - 86400 * 8 },
			};
		}
		update(window());
	}));
	loadBugs();
	refreshRows();

	show();
	raise();
	setFocus();
	_appear.start([=] {
		update();
		if (!_appear.animating() && !_hiding) {
			_below.ready();
			place();
		}
	}, 0., 1., 200, anim::easeOutCubic);
}

QRect Desk::window() const {
	const auto w = std::min(Px(860), width() - Px(24));
	const auto h = std::min(Px(520), height() - Px(24));
	return QRect((width() - w) / 2, (height() - h) / 2, w, h);
}

int Desk::column() const {
	return (window().width() < Px(700)) ? Px(58) : Px(190);
}

QRect Desk::content() const {
	return window().marginsRemoved({
		column() + Px(20),
		Px(58),
		Px(20),
		Px(16) });
}

bool Desk::narrow() const {
	return content().width() < Px(480);
}

QRect Desk::searchRect() const {
	const auto area = listRect();
	return QRect(area.x(), content().y(), area.width(), Px(36));
}

QRect Desk::listRect() const {
	const auto area = content();
	const auto wide = (_page == Page::Team || narrow())
		? area.width()
		: (area.width() * 55 / 100);
	return QRect(
		area.x(),
		area.y() + Px(44),
		wide,
		area.height() - Px(44));
}

QRect Desk::cardRect() const {
	const auto area = content();
	if (narrow()) {
		return area;
	}
	const auto left = listRect().x() + listRect().width() + Px(14);
	return QRect(
		left,
		area.y(),
		area.x() + area.width() - left,
		std::min(area.height(), Px(372)));
}

// Fields are shown only while they are really seen.
void Desk::place() {
	const auto ready = !_hiding && !_appear.animating();
	const auto set = [&](Ui::InputField *field, QRect rect, bool shown) {
		if (shown) {
			field->resizeToWidth(rect.width());
			field->move(
				rect.x(),
				rect.y() + (rect.height() - field->height()) / 2);
		}
		if (field->isHidden() == shown) {
			field->setVisible(shown);
		}
	};
	const auto card = cardRect();
	const auto marks = (_page == Page::Marks);
	const auto one = marks && narrow() && _chosen;
	set(
		_search,
		searchRect().marginsRemoved({ Px(36), 0, Px(12), 0 }),
		ready && ((marks && !one) || _page == Page::Team));
	set(
		_caption,
		QRect(card.x() + Px(28), card.y() + Px(212), card.width() - Px(56), Px(34)),
		ready && marks && _chosen && (_now >= 0));
	const auto area = content();
	const auto text = QRect(
		area.x() + Px(14),
		area.y() + Px(36),
		area.width() - Px(28),
		Px(124));
	const auto shown = ready && (_page == Page::Everyone);
	if (shown) {
		_text->resizeToWidth(text.width());
		_text->move(text.topLeft());
	}
	if (_text->isHidden() == shown) {
		_text->setVisible(shown);
	}
	update();
}

void Desk::hit(QRect rect, int key, Fn<void()> callback) {
	const auto seen = _hitClip.isNull() ? rect : rect.intersected(_hitClip);
	if (!seen.isEmpty()) {
		_hits.push_back({ seen, key, std::move(callback) });
	}
}

double Desk::over(int key) {
	return _soft.to(key, (_over == key) ? 1. : 0.);
}

double Desk::down(int key) {
	return _soft.to(kPress + key, (_down == key) ? 1. : 0., 100);
}

int Desk::buttonWidth(const QString &text) const {
	return QFontMetrics(PanelFont(13, true)).horizontalAdvance(text) + Px(36);
}

void Desk::label(
		QPainter &p,
		QRect rect,
		const QString &text,
		int size,
		bool bold,
		QColor color,
		Qt::Alignment align) {
	p.setFont(PanelFont(size, bold));
	p.setPen(color);
	p.drawText(
		rect,
		align,
		p.fontMetrics().elidedText(text, Qt::ElideRight, rect.width()));
}

void Desk::button(
		QPainter &p,
		QRect rect,
		const QString &text,
		bool main,
		int key,
		Fn<void()> callback) {
	const auto light = over(key);
	const auto cut = int(base::SafeRound(Px(2) * down(key)));
	const auto color = main
		? Ui::Sand::Blend(Ui::Sand::Accent(), Ui::Sand::Bg(), 0.12 * light)
		: Ui::Sand::Blend(Ui::Sand::Hover(), Ui::Sand::Fg(), 0.1 * light);
	Ui::Sand::PaintPanel(p, rect.marginsRemoved({ cut, cut, cut, cut }), color);
	label(
		p,
		rect,
		text,
		13,
		true,
		main ? Ui::Sand::OnAccent() : Ui::Sand::Fg(),
		Qt::AlignCenter);
	hit(rect, key, std::move(callback));
}

void Desk::photo(QPainter &p, QRect rect, uint64 key) {
	const auto peer = _session->data().peerLoaded(PeerOf(key));
	if (!peer) {
		Ui::Sand::PaintUserpic(p, rect, QString::number(key));
		return;
	}
	const auto size = rect.width() * style::DevicePixelRatio();
	auto &photo = _photos[key];
	if (photo.image.isNull() || photo.size < size) {
		peer->loadUserpic();
		photo.size = size;
		photo.image = PeerData::GenerateUserpicImage(peer, photo.view, size);
	}
	p.setRenderHint(QPainter::SmoothPixmapTransform);
	p.drawImage(rect, photo.image);
}

void Desk::nameWithMark(
		QPainter &p,
		QRect rect,
		uint64 key,
		const Entry &entry,
		int size,
		bool center) {
	const auto side = Px(size + 5);
	const auto step = side + Px(4);
	const auto add = int(entry.size()) * step;
	p.setFont(PanelFont(size, true));
	const auto metrics = p.fontMetrics();
	const auto name = metrics.elidedText(
		NameOf(_session, key),
		Qt::ElideRight,
		rect.width() - add);
	const auto wide = metrics.horizontalAdvance(name);
	auto left = rect.x()
		+ (center ? ((rect.width() - wide - add) / 2) : 0);
	for (const auto &given : entry) {
		SandMarks::Paint(
			p,
			QRectF(left, rect.y() + (rect.height() - side) / 2., side, side),
			given.mark,
			Ui::Sand::Fg());
		left += step;
	}
	p.setPen(Ui::Sand::Fg());
	p.drawText(
		QRect(left, rect.y(), wide + Px(2), rect.height()),
		Qt::AlignLeft | Qt::AlignVCenter,
		name);
}

void Desk::empty(QPainter &p, QRect rect, const QString &text) {
	p.setFont(PanelFont(13, false));
	p.setPen(Ui::Sand::Sub());
	p.drawText(
		rect.marginsRemoved({ Px(16), 0, Px(16), 0 }),
		Qt::AlignCenter | Qt::TextWordWrap,
		text);
}

void Desk::paintEvent(QPaintEvent *e) {
	const auto shown = _appear.value(_hiding ? 0. : 1.);
	if (_hiding && !_appear.animating()) {
		return;
	}
	auto p = QPainter(this);
	p.setRenderHint(QPainter::Antialiasing);
	_below.paint(p, e->rect());
	p.fillRect(e->rect(), QColor(0, 0, 0, int(150 * shown)));
	const auto area = window();
	if (shown < 1.) {
		p.setOpacity(shown);
		p.translate(0, (1. - shown) * Px(18));
	}
	_hits.clear();
	_hitClip = QRect();
	hit(rect(), 1, [=] { hideAnimated(); });
	hit(area, 2, nullptr);

	const auto radius = Px(26);
	Ui::Sand::PaintPanel(p, area, Ui::Sand::Bg(), radius);
	auto line = QPen(Ui::Sand::Hover());
	line.setWidthF(1.);
	paintColumn(p);
	p.setPen(line);
	p.setBrush(Qt::NoBrush);
	p.drawRoundedRect(QRectF(area).adjusted(.5, .5, -.5, -.5), radius, radius);

	using Ui::Sand::Word;
	const auto place = content();
	const auto title = QRect(
		place.x() + Px(2),
		area.y() + Px(14),
		place.width() - Px(40),
		Px(36));
	label(p, title, [&] {
		switch (_page) {
		case Page::Home: return Word("Main", "Главная");
		case Page::Marks: return Word("Badges", "Галочки");
		case Page::Everyone: return Word("To everyone", "Сообщение всем");
		case Page::Bugs: return Word("Bugs", "Баги");
		case Page::Versions: return Word("Versions", "Версии");
		case Page::Team: return Word("Team", "Команда");
		case Page::Journal: return Word("Journal", "Журнал");
		}
		return QString();
	}(), 21, true, Ui::Sand::Fg());

	const auto close = QRect(
		area.x() + area.width() - Px(48),
		area.y() + Px(14),
		Px(32),
		Px(32));
	Ui::Sand::PaintCircle(p, close, Ui::Sand::Blend(
		Ui::Sand::Panel(),
		Ui::Sand::Hover(),
		over(3)));
	const auto skip = Px(7);
	PaintGlyph(
		p,
		QRectF(close).adjusted(skip, skip, -skip, -skip),
		Glyph::Close,
		Ui::Sand::Fg());
	hit(close, 3, [=] { hideAnimated(); });

	const auto turn = _turn.value(1.);
	p.save();
	p.setClipRect(area, Qt::IntersectClip);
	if (turn < 1.) {
		p.setOpacity(p.opacity() * turn);
		p.translate(0, (1. - turn) * Px(8));
	}
	_full = 0;
	_rowsRect = QRect();
	switch (_page) {
	case Page::Home: paintHome(p, place); break;
	case Page::Marks: paintMarks(p); break;
	case Page::Everyone: paintEveryone(p, place); break;
	case Page::Bugs: paintBugs(p, place); break;
	case Page::Versions: paintVersions(p, place); break;
	case Page::Team: paintTeam(p); break;
	case Page::Journal: paintJournal(p, place, false); break;
	}
	p.restore();
	_soft.start();
}

void Desk::paintColumn(QPainter &p) {
	using Ui::Sand::Word;
	const auto area = window();
	const auto wide = column();
	const auto small = (wide < Px(100));
	const auto fg = Ui::Sand::Fg();
	const auto sub = Ui::Sand::Sub();
	p.save();
	p.setClipRect(QRect(area.x(), area.y(), wide, area.height()), Qt::IntersectClip);
	Ui::Sand::PaintPanel(
		p,
		area,
		Ui::Sand::Blend(Ui::Sand::Bg(), Ui::Sand::Panel(), 0.6),
		Px(26));
	p.restore();
	if (!small) {
		label(
			p,
			QRect(area.x() + Px(20), area.y() + Px(14), wide - Px(30), Px(36)),
			Word("Admin panel", "Админка"),
			17,
			true,
			fg);
	}
	const auto bugs = newBugs();
	const auto items = std::array{
		std::tuple(Page::Home, Glyph::Home, Word("Main", "Главная"), 0),
		std::tuple(
			Page::Marks,
			Glyph::Badge,
			Word("Badges", "Галочки"),
			int(Current().size())),
		std::tuple(
			Page::Everyone,
			Glyph::Bell,
			Word("To everyone", "Сообщение всем"),
			0),
		std::tuple(Page::Bugs, Glyph::Pulse, Word("Bugs", "Баги"), bugs),
		std::tuple(
			Page::Versions,
			Glyph::Download,
			Word("Versions", "Версии"),
			0),
		std::tuple(
			Page::Team,
			Glyph::Person,
			Word("Team", "Команда"),
			int(Testers().size())),
		std::tuple(
			Page::Journal,
			Glyph::Journal,
			Word("Journal", "Журнал"),
			0),
	};
	const auto high = Px(38);
	const auto step = std::min(
		Px(42),
		(area.height() - Px(58) - Px(40)) / int(items.size()));
	auto top = area.y() + Px(58);
	for (const auto &[page, glyph, text, count] : items) {
		const auto key = 10 + int(page);
		const auto row = QRect(
			area.x() + Px(10),
			top,
			wide - Px(20),
			std::min(high, step));
		const auto active = _soft.to(
			30 + int(page),
			(_page == page) ? 1. : 0.,
			180);
		const auto base = Ui::Sand::Blend(
			Ui::Sand::Bg(),
			Ui::Sand::Panel(),
			0.6);
		const auto hover = Ui::Sand::Blend(base, Ui::Sand::Hover(), over(key));
		if (active > 0. || over(key) > 0.) {
			Ui::Sand::PaintPanel(
				p,
				row,
				Ui::Sand::Blend(hover, Ui::Sand::Accent(), active),
				Px(13));
		}
		const auto color = Ui::Sand::Blend(fg, Ui::Sand::OnAccent(), active);
		const auto size = Px(19);
		PaintGlyph(
			p,
			QRectF(
				small ? (row.x() + (row.width() - size) / 2) : (row.x() + Px(11)),
				row.y() + (row.height() - size) / 2.,
				size,
				size),
			glyph,
			color);
		if (!small) {
			const auto number = count ? QString::number(count) : QString();
			label(
				p,
				row.marginsRemoved({ Px(40), 0, Px(34), 0 }),
				text,
				13,
				_page == page,
				color);
			label(
				p,
				row.marginsRemoved({ Px(40), 0, Px(12), 0 }),
				number,
				12,
				false,
				Ui::Sand::Blend(sub, Ui::Sand::OnAccent(), active),
				Qt::AlignRight | Qt::AlignVCenter);
		} else if (count && page == Page::Bugs) {
			const auto dot = Px(7);
			Ui::Sand::PaintPanel(
				p,
				QRect(
					row.x() + row.width() - dot - Px(5),
					row.y() + Px(5),
					dot,
					dot),
				color);
		}
		hit(row, key, [=, page = page] { open(page); });
		top += step;
	}
	// Who sees the badges now.
	const auto good = connected();
	const auto dot = Px(7);
	const auto bottom = area.y() + area.height() - Px(34);
	Ui::Sand::PaintPanel(
		p,
		QRect(
			small ? (area.x() + (wide - dot) / 2) : (area.x() + Px(20)),
			bottom + (Px(22) - dot) / 2,
			dot,
			dot),
		good ? fg : sub);
	if (!small) {
		label(
			p,
			QRect(area.x() + Px(34), bottom, wide - Px(42), Px(22)),
			good
				? Word("Everyone sees the badges", "Галочки видят все")
				: Word("Connecting...", "Подключаюсь…"),
			12,
			false,
			sub);
	}
}

void Desk::paintHome(QPainter &p, QRect rect) {
	using Ui::Sand::Word;
	const auto fg = Ui::Sand::Fg();
	const auto sub = Ui::Sand::Sub();
	const auto gap = Px(10);
	const auto tiles = std::array{
		std::tuple(
			QString::number(Current().size()),
			Word("with a badge", "с галочкой"),
			Page::Marks),
		std::tuple(
			_bugsLoading ? u"…"_q : QString::number(newBugs()),
			Word("new bugs", "новые баги"),
			Page::Bugs),
		std::tuple(
			_releases.empty()
				? QString::fromLatin1(SandUpdate::kVersion)
				: _releases.front().version.startsWith('v')
				? _releases.front().version.mid(1)
				: _releases.front().version,
			Word("last version", "последняя версия"),
			Page::Versions),
		std::tuple(
			QString::number(Testers().size()),
			Word("testers", "тестеры"),
			Page::Team),
	};
	const auto wide = (rect.width() - 3 * gap) / 4;
	const auto high = Px(82);
	auto left = rect.x();
	auto key = 50;
	for (const auto &[number, text, page] : tiles) {
		const auto tile = QRect(left, rect.y(), wide, high);
		Ui::Sand::PaintPanel(
			p,
			tile,
			Ui::Sand::Blend(Ui::Sand::Panel(), Ui::Sand::Hover(), over(key)),
			Px(20));
		const auto inside = tile.marginsRemoved({ Px(14), 0, Px(8), 0 });
		label(
			p,
			QRect(inside.x(), tile.y() + Px(12), inside.width(), Px(38)),
			number,
			30,
			true,
			fg);
		label(
			p,
			QRect(inside.x(), tile.y() + Px(52), inside.width(), Px(18)),
			text,
			12,
			false,
			sub);
		hit(tile, key++, [=, page = page] { open(page); });
		left += wide + gap;
	}
	const auto under = rect.y() + high + gap;
	const auto bottom = rect.y() + rect.height() - Px(36);
	const auto middle = std::max(bottom - Px(12) - under, 0);
	const auto part = narrow() ? rect.width() : (rect.width() * 54 / 100);
	if (middle > Px(90)) {
		paintChart(p, QRect(rect.x(), under, part, middle));
		if (!narrow()) {
			const auto last = QRect(
				rect.x() + part + gap,
				under,
				rect.width() - part - gap,
				middle);
			Ui::Sand::PaintPanel(p, last, Ui::Sand::Panel(), Px(20));
			auto top = last.y() + Px(12);
			label(
				p,
				QRect(last.x() + Px(16), top, last.width() - Px(32), Px(20)),
				Word("Latest", "Последнее"),
				12,
				true,
				sub);
			top += Px(28);
			auto list = std::vector<Event>();
			for (const auto &record : Journal()) {
				if (list.size() == 12) {
					break;
				}
				auto event = ParseEvent(_session, record);
				if (!event.text.isEmpty()) {
					list.push_back(std::move(event));
				}
			}
			for (const auto &release : _releases) {
				if (release.date) {
					list.push_back({
						.text = Word("%1 is out", "Вышла %1").arg(
							release.version.startsWith('v')
								? release.version.mid(1)
								: release.version),
						.date = release.date,
					});
				}
			}
			ranges::stable_sort(list, ranges::greater(), &Event::date);
			const auto step = Px(32);
			for (const auto &event : list) {
				if (top + step > last.y() + last.height()) {
					break;
				}
				const auto row = QRect(
					last.x() + Px(16),
					top,
					last.width() - Px(32),
					step);
				label(
					p,
					row.marginsRemoved({ 0, 0, Px(62), 0 }),
					event.text,
					13,
					false,
					fg);
				label(
					p,
					row,
					When(event.date),
					12,
					false,
					sub,
					Qt::AlignRight | Qt::AlignVCenter);
				top += step;
			}
			if (list.empty()) {
				empty(p, last, Word("Nothing yet", "Пока пусто"));
			}
		}
	}
	auto x = rect.x();
	const auto add = [&](
			const QString &text,
			bool main,
			int key,
			Fn<void()> callback) {
		const auto w = buttonWidth(text);
		if (x + w <= rect.x() + rect.width()) {
			button(
				p,
				QRect(x, bottom, w, Px(36)),
				text,
				main,
				key,
				std::move(callback));
			x += w + Px(8);
		}
	};
	add(Word("Give a badge", "Выдать галочку"), true, 61, [=] {
		open(Page::Marks);
		_search->setFocusFast();
	});
	add(Word("Write to everyone", "Написать всем"), false, 62, [=] {
		open(Page::Everyone);
	});
	add(Word("Release a version", "Выпустить версию"), false, 63, [=] {
		File::OpenUrl(QString::fromLatin1(kReleasePage));
	});
}

void Desk::paintChart(QPainter &p, QRect rect) {
	using Ui::Sand::Word;
	constexpr auto kShown = 6;
	Ui::Sand::PaintPanel(p, rect, Ui::Sand::Panel(), Px(20));
	label(
		p,
		QRect(rect.x() + Px(16), rect.y() + Px(12), rect.width() - Px(32), Px(20)),
		Word("Downloads by versions", "Скачивания по версиям"),
		12,
		true,
		Ui::Sand::Sub());
	if (_releases.empty()) {
		empty(p, rect, _releasesLoading
			? Word("Loading...", "Загружаю…")
			: Word("GitHub does not answer", "GitHub не отвечает"));
		return;
	}
	const auto count = std::min(int(_releases.size()), kShown);
	auto most = 1;
	for (auto i = 0; i != count; ++i) {
		most = std::max(most, _releases[i].count);
	}
	const auto inside = rect.marginsRemoved({ Px(18), Px(56), Px(18), Px(34) });
	const auto cell = inside.width() / double(count);
	const auto wide = std::min(int(cell * 0.72), Px(52));
	for (auto i = 0; i != count; ++i) {
		const auto &release = _releases[count - 1 - i];
		const auto newest = (i == count - 1);
		const auto high = std::max(
			int(base::SafeRound(inside.height() * release.count / double(most))),
			Px(5));
		const auto left = int(inside.x() + cell * i + (cell - wide) / 2.);
		const auto bar = QRect(
			left,
			inside.y() + inside.height() - high,
			wide,
			high);
		Ui::Sand::PaintPanel(
			p,
			bar,
			newest
				? Ui::Sand::Accent()
				: Ui::Sand::Blend(Ui::Sand::Hover(), Ui::Sand::Fg(), 0.14),
			std::min(Px(8), high / 2));
		label(
			p,
			QRect(int(inside.x() + cell * i), bar.y() - Px(18), int(cell), Px(16)),
			QString::number(release.count),
			11,
			newest,
			newest ? Ui::Sand::Fg() : Ui::Sand::Sub(),
			Qt::AlignCenter);
		label(
			p,
			QRect(
				int(inside.x() + cell * i),
				inside.y() + inside.height() + Px(6),
				int(cell),
				Px(18)),
			release.version.startsWith('v')
				? release.version.mid(1)
				: release.version,
			11,
			newest,
			Ui::Sand::Sub(),
			Qt::AlignCenter);
	}
}

void Desk::rows(
		QPainter &p,
		QRect rect,
		int count,
		int step,
		Fn<void(int, QRect)> paint) {
	_full = count * step;
	_rowsRect = rect;
	_scroll = std::clamp(_scroll, 0, scrollMax());
	p.save();
	p.setClipRect(rect, Qt::IntersectClip);
	_hitClip = rect;
	const auto from = std::max(_scroll / step, 0);
	const auto till = std::min((_scroll + rect.height()) / step + 1, count);
	for (auto i = from; i < till; ++i) {
		paint(i, QRect(
			rect.x(),
			rect.y() + i * step - _scroll,
			rect.width(),
			step));
	}
	_hitClip = QRect();
	p.restore();
}

void Desk::paintSearch(QPainter &p) {
	const auto field = searchRect();
	Ui::Sand::PaintPanel(p, field, Ui::Sand::Panel());
	const auto size = Px(17);
	PaintGlyph(
		p,
		QRectF(
			field.x() + Px(13),
			field.y() + (field.height() - size) / 2.,
			size,
			size),
		Glyph::Search,
		Ui::Sand::Sub());
	hit(field, 5, [=] { _search->setFocusFast(); });
}

void Desk::paintMarks(QPainter &p) {
	using Ui::Sand::Word;
	const auto one = narrow() && _chosen;
	if (!one) {
		paintSearch(p);
		const auto list = listRect();
		const auto given = int(_given.size());
		const auto count = given + int(_found.size());
		if (!count) {
			empty(p, list, _query.isEmpty()
				? Word("Nobody yet", "Пока никому")
				: (_searchTimer.isActive() || _searchRequest)
				? Word("Searching...", "Ищу…")
				: Word("Nothing is found.", "Ничего не найдено."));
		}
		rows(p, list, count, Px(52), [&](int index, QRect row) {
			const auto fresh = (index >= given);
			const auto key = fresh ? _found[index - given] : _given[index];
			const auto id = kList + index;
			const auto active = (_chosen == key) ? 1. : 0.;
			const auto light = std::max(active, over(id) * 0.6);
			if (light > 0.) {
				Ui::Sand::PaintPanel(
					p,
					row.marginsRemoved({ 0, Px(1), 0, Px(1) }),
					Ui::Sand::Blend(
						Ui::Sand::Bg(),
						Ui::Sand::Panel(),
						light),
					Px(18));
			}
			const auto size = Px(34);
			photo(
				p,
				QRect(
					row.x() + Px(8),
					row.y() + (row.height() - size) / 2,
					size,
					size),
				key);
			const auto i = Current().find(key);
			const auto entry = (i != end(Current())) ? i->second : Entry();
			const auto term = entry.empty() ? Given() : entry.front();
			const auto right = fresh
				? Word("Give", "Выдать")
				: Ended(term)
				? Word("ended", "срок вышел")
				: term.till.isValid()
				? (Word("till ", "до ") + term.till.toString(u"dd.MM.yy"_q))
				: Word("forever", "навсегда");
			auto names = QStringList();
			for (const auto &given : entry) {
				names.push_back(given.title.isEmpty()
					? SandMarks::Name(given.mark)
					: given.title);
			}
			const auto text = row.marginsRemoved({ Px(52), 0, Px(84), 0 });
			nameWithMark(
				p,
				QRect(text.x(), row.y() + Px(7), text.width(), Px(20)),
				key,
				entry,
				13,
				false);
			label(
				p,
				QRect(text.x(), row.y() + Px(27), text.width(), Px(17)),
				!names.isEmpty()
					? names.join(u", "_q)
					: peerIsChannel(PeerOf(key))
					? Word("Channel", "Канал")
					: (u"ID "_q + KeyText(key)),
				12,
				false,
				Ui::Sand::Sub());
			label(
				p,
				row.marginsRemoved({ 0, 0, Px(12), 0 }),
				right,
				12,
				fresh,
				fresh ? Ui::Sand::Fg() : Ui::Sand::Sub(),
				Qt::AlignRight | Qt::AlignVCenter);
			hit(row, id, [=] { choose(key); });
		});
	}
	if (one || !narrow()) {
		paintCard(p);
	}
}

void Desk::paintCard(QPainter &p) {
	using Ui::Sand::Word;
	const auto card = cardRect();
	const auto fg = Ui::Sand::Fg();
	const auto sub = Ui::Sand::Sub();
	const auto dim = Ui::Sand::Hover();
	Ui::Sand::PaintPanel(p, card, Ui::Sand::Panel(), Px(22));
	hit(card, 4, nullptr);
	if (!_chosen) {
		empty(p, card, Word(
			"Choose somebody on the left or find a person or a channel.",
			"Выбери слева или найди человека или канал: имя, @имя, ссылка, ID."));
		return;
	}
	if (narrow()) {
		const auto back = QRect(card.x() + Px(12), card.y() + Px(12), Px(32), Px(32));
		Ui::Sand::PaintCircle(p, back, dim);
		const auto skip = Px(7);
		PaintGlyph(
			p,
			QRectF(back).adjusted(skip, skip, -skip, -skip),
			Glyph::Back,
			fg);
		hit(back, 70, [=] { choose(0); });
	}
	const auto size = Px(50);
	photo(
		p,
		QRect(card.x() + (card.width() - size) / 2, card.y() + Px(12), size, size),
		_chosen);
	const auto inside = card.marginsRemoved({ Px(16), 0, Px(16), 0 });
	nameWithMark(
		p,
		QRect(inside.x(), card.y() + Px(66), inside.width(), Px(24)),
		_chosen,
		_set,
		16,
		true);
	label(
		p,
		QRect(inside.x(), card.y() + Px(89), inside.width(), Px(18)),
		(peerIsChannel(PeerOf(_chosen))
			? Word("Channel", "Канал")
			: u"ID "_q + KeyText(_chosen)),
		12,
		false,
		sub,
		Qt::AlignCenter);

	// Up to three badges, the numbers are their order.
	const auto &all = SandMarks::All();
	const auto columns = 6;
	const auto gap = Px(6);
	const auto cell = std::min(
		(inside.width() - (columns - 1) * gap) / columns,
		Px(42));
	const auto left = inside.x()
		+ (inside.width() - columns * cell - (columns - 1) * gap) / 2;
	for (auto i = 0; i != int(all.size()); ++i) {
		const auto id = all[i];
		const auto area = QRect(
			left + (i % columns) * (cell + gap),
			card.y() + Px(114) + (i / columns) * (cell + gap),
			cell,
			cell);
		const auto found = ranges::find(_set, id, &Given::mark);
		const auto index = (found != end(_set))
			? int(found - begin(_set))
			: -1;
		const auto active = (index >= 0);
		Ui::Sand::PaintPanel(
			p,
			area,
			active
				? Ui::Sand::Accent()
				: Ui::Sand::Blend(dim, fg, 0.1 * over(72 + i)),
			Px(13));
		const auto side = Px(24);
		SandMarks::Paint(
			p,
			QRectF(
				area.x() + (cell - side) / 2.,
				area.y() + (cell - side) / 2.,
				side,
				side),
			id,
			active ? Ui::Sand::OnAccent() : fg);
		if (active) {
			const auto dot = Px(15);
			const auto place = QRect(
				area.x() + cell - dot + Px(3),
				area.y() - Px(3),
				dot,
				dot);
			const auto now = (index == _now);
			Ui::Sand::PaintPanel(
				p,
				place,
				now ? Ui::Sand::OnAccent() : sub);
			label(
				p,
				place,
				QString::number(index + 1),
				10,
				true,
				now ? Ui::Sand::Accent() : Ui::Sand::Bg(),
				Qt::AlignCenter);
		}
		hit(area, 72 + i, [=] { press(id); });
	}

	const auto chosen = (_now >= 0 && _now < int(_set.size()));
	const auto field = QRect(inside.x(), card.y() + Px(212), inside.width(), Px(34));
	const auto terms = card.y() + Px(254);
	if (chosen) {
		Ui::Sand::PaintPanel(p, field, dim);
		hit(field, 71, [=] { _caption->setFocusFast(); });
		const auto today = QDate::currentDate();
		const auto list = std::array{
			std::pair(Word("Week", "Неделя"), today.addDays(7)),
			std::pair(Word("Month", "Месяц"), today.addMonths(1)),
			std::pair(Word("Year", "Год"), today.addYears(1)),
			std::pair(Word("Forever", "Навсегда"), QDate()),
		};
		const auto pill = (inside.width() - 3 * Px(5)) / 4;
		for (auto i = 0; i != 4; ++i) {
			const auto till = list[i].second;
			const auto area = QRect(
				inside.x() + i * (pill + Px(5)),
				terms,
				pill,
				Px(30));
			const auto active = (_set[_now].till == till);
			Ui::Sand::PaintPanel(
				p,
				area,
				active
					? Ui::Sand::Accent()
					: Ui::Sand::Blend(dim, fg, 0.1 * over(90 + i)));
			label(
				p,
				area,
				list[i].first,
				11,
				true,
				active ? Ui::Sand::OnAccent() : fg,
				Qt::AlignCenter);
			hit(area, 90 + i, [=] {
				if (_now >= 0 && _now < int(_set.size())) {
					_set[_now].till = till;
					update(window());
				}
			});
		}
		const auto till = _set[_now].till;
		label(
			p,
			QRect(inside.x(), terms + Px(30), inside.width(), Px(18)),
			SandMarks::Name(_set[_now].mark) + (till.isValid()
				? (u", "_q
					+ Word("till ", "до ")
					+ till.toString(u"dd.MM.yyyy"_q))
				: QString()),
			11,
			false,
			sub,
			Qt::AlignCenter);
	} else {
		empty(
			p,
			QRect(inside.x(), field.y(), inside.width(), Px(80)),
			Word(
				"Choose badges, up to three.",
				"Выбери галочки, можно до трёх."));
	}
	const auto bottom = card.y() + Px(306);
	const auto has = Current().contains(_chosen);
	const auto take = has ? (inside.width() * 34 / 100) : 0;
	button(
		p,
		QRect(
			inside.x(),
			bottom,
			inside.width() - take - (has ? Px(8) : 0),
			Px(36)),
		has ? Word("Save", "Сохранить") : Word("Give", "Выдать"),
		true,
		100,
		[=] { saveChosen(); });
	if (has) {
		button(
			p,
			QRect(
				inside.x() + inside.width() - take,
				bottom,
				take,
				Px(36)),
			Word("Take", "Забрать"),
			false,
			101,
			[=] { takeChosen(); });
	}
}

void Desk::paintEveryone(QPainter &p, QRect rect) {
	using Ui::Sand::Word;
	label(
		p,
		QRect(rect.x() + Px(2), rect.y(), rect.width(), Px(20)),
		Word(
			"Everyone who has Sandgram sees it once, within 15 minutes.",
			"Его один раз увидят все, у кого Sandgram, в течение 15 минут."),
		12,
		false,
		Ui::Sand::Sub());
	const auto text = QRect(rect.x(), rect.y() + Px(30), rect.width(), Px(136));
	Ui::Sand::PaintPanel(p, text, Ui::Sand::Panel(), Px(20));
	hit(text, 130, [=] { _text->setFocusFast(); });
	const auto word = _sure
		? Word("Really send it to everyone?", "Точно отправить всем?")
		: Word("Send", "Отправить");
	button(
		p,
		QRect(rect.x(), text.y() + text.height() + Px(10), buttonWidth(word), Px(36)),
		word,
		true,
		131,
		[=] { sendAll(); });
	const auto top = text.y() + text.height() + Px(60);
	const auto left = rect.y() + rect.height() - top;
	if (left > Px(40)) {
		paintJournal(p, QRect(rect.x(), top, rect.width(), left), true);
	}
}

void Desk::paintJournal(QPainter &p, QRect rect, bool announces) {
	using Ui::Sand::Word;
	auto list = std::vector<Event>();
	for (const auto &record : Journal()) {
		if (list.size() == 200) {
			break;
		} else if (announces && !record.text.trimmed().startsWith('!')) {
			continue;
		}
		auto event = ParseEvent(_session, record);
		if (!event.text.isEmpty()) {
			list.push_back(std::move(event));
		}
	}
	if (list.empty()) {
		empty(p, rect, Word("Nothing yet", "Пока пусто"));
	}
	rows(p, rect, int(list.size()), Px(44), [&](int index, QRect row) {
		const auto &event = list[index];
		Ui::Sand::PaintPanel(
			p,
			row.marginsRemoved({ 0, Px(2), 0, Px(2) }),
			Ui::Sand::Panel(),
			Px(14));
		const auto inside = row.marginsRemoved({ Px(14), 0, Px(14), 0 });
		const auto right = event.by.isEmpty()
			? When(event.date)
			: (event.by + u", "_q + When(event.date));
		const auto wide = std::min(
			QFontMetrics(PanelFont(12, false)).horizontalAdvance(right) + Px(4),
			inside.width() / 2);
		label(
			p,
			inside.marginsRemoved({ 0, 0, wide + Px(10), 0 }),
			event.text,
			13,
			false,
			Ui::Sand::Fg());
		label(
			p,
			QRect(
				inside.x() + inside.width() - wide,
				inside.y(),
				wide,
				inside.height()),
			right,
			12,
			false,
			Ui::Sand::Sub(),
			Qt::AlignRight | Qt::AlignVCenter);
	});
}

void Desk::paintBugs(QPainter &p, QRect rect) {
	using Ui::Sand::Word;
	if (_bugs.empty()) {
		empty(p, rect, _bugsLoading
			? Word("Searching...", "Ищу…")
			: Word(
				"No bugs. Here are the messages with #sandgrambug.",
				"Багов нет. Сюда приходят сообщения с #sandgrambug."));
	}
	rows(p, rect, int(_bugs.size()), Px(66), [&](int index, QRect row) {
		const auto &bug = _bugs[index];
		const auto id = kList + index;
		const auto area = row.marginsRemoved({ 0, Px(3), 0, Px(3) });
		Ui::Sand::PaintPanel(
			p,
			area,
			Ui::Sand::Blend(Ui::Sand::Panel(), Ui::Sand::Hover(), over(id)),
			Px(18));
		hit(area, id, [=] { showBug(bug); });
		const auto size = Px(38);
		photo(
			p,
			QRect(
				area.x() + Px(11),
				area.y() + (area.height() - size) / 2,
				size,
				size),
			bug.peer->id.value);
		const auto word = Word("Close the bug", "Закрыть");
		const auto wide = buttonWidth(word) - Px(8);
		const auto text = area.marginsRemoved({
			Px(60),
			0,
			wide + Px(20),
			0 });
		label(
			p,
			QRect(text.x(), area.y() + Px(9), text.width(), Px(20)),
			bug.peer->name() + u", "_q + When(bug.date),
			13,
			true,
			Ui::Sand::Fg());
		label(
			p,
			QRect(text.x(), area.y() + Px(30), text.width(), Px(18)),
			bug.text,
			12,
			false,
			Ui::Sand::Sub());
		button(
			p,
			QRect(
				area.x() + area.width() - wide - Px(12),
				area.y() + (area.height() - Px(30)) / 2,
				wide,
				Px(30)),
			word,
			false,
			kList + 5000 + index,
			[=] { closeBug(bug); });
	});
}

void Desk::paintVersions(QPainter &p, QRect rect) {
	using Ui::Sand::Word;
	const auto word = Word("Release a version", "Выпустить версию");
	button(
		p,
		QRect(rect.x(), rect.y(), buttonWidth(word), Px(36)),
		word,
		true,
		110,
		[=] { File::OpenUrl(QString::fromLatin1(kReleasePage)); });
	auto total = 0, most = 1;
	for (const auto &release : _releases) {
		total += release.count;
		most = std::max(most, release.count);
	}
	label(
		p,
		QRect(rect.x(), rect.y(), rect.width() - Px(4), Px(36)),
		total ? (Word("Total: ", "Всего: ") + QString::number(total)) : QString(),
		13,
		true,
		Ui::Sand::Sub(),
		Qt::AlignRight | Qt::AlignVCenter);
	const auto list = rect.marginsRemoved({ 0, Px(46), 0, 0 });
	if (_releases.empty()) {
		empty(p, list, _releasesLoading
			? Word("Loading...", "Загружаю…")
			: Word("GitHub does not answer", "GitHub не отвечает"));
	}
	const auto own = QString::fromLatin1(SandUpdate::kVersion);
	rows(p, list, int(_releases.size()), Px(44), [&](int index, QRect row) {
		const auto &release = _releases[index];
		const auto area = row.marginsRemoved({ 0, Px(2), 0, Px(2) });
		Ui::Sand::PaintPanel(p, area, Ui::Sand::Panel(), Px(14));
		const auto name = release.version.startsWith('v')
			? release.version.mid(1)
			: release.version;
		label(
			p,
			QRect(area.x() + Px(14), area.y(), Px(64), area.height()),
			name,
			14,
			true,
			Ui::Sand::Fg());
		label(
			p,
			QRect(area.x() + Px(80), area.y(), Px(80), area.height()),
			(name == own) ? Word("yours", "у тебя") : When(release.date),
			12,
			false,
			Ui::Sand::Sub());
		const auto from = area.x() + Px(170);
		const auto full = area.x() + area.width() - Px(64) - from;
		const auto line = Px(6);
		if (full > Px(40)) {
			const auto y = area.y() + (area.height() - line) / 2;
			Ui::Sand::PaintPanel(
				p,
				QRect(from, y, full, line),
				Ui::Sand::Hover());
			Ui::Sand::PaintPanel(
				p,
				QRect(
					from,
					y,
					std::max(int(full * double(release.count) / most), line),
					line),
				Ui::Sand::Fg());
		}
		label(
			p,
			area.marginsRemoved({ 0, 0, Px(14), 0 }),
			QString::number(release.count),
			13,
			true,
			Ui::Sand::Fg(),
			Qt::AlignRight | Qt::AlignVCenter);
	});
}

void Desk::paintTeam(QPainter &p) {
	using Ui::Sand::Word;
	paintSearch(p);
	const auto list = listRect();
	const auto word = Word("Admins of the channel", "Админы канала");
	const auto wide = buttonWidth(word);
	const auto top = list.y();
	label(
		p,
		QRect(list.x() + Px(4), top, list.width() - wide - Px(12), Px(34)),
		Word(
			"Admins do everything here, testers get a version earlier.",
			"Админы могут всё, тестеры получают версию раньше."),
		12,
		false,
		Ui::Sand::Sub());
	button(
		p,
		QRect(list.x() + list.width() - wide, top, wide, Px(34)),
		word,
		false,
		120,
		[=] { helpers(); });
	const auto area = list.marginsRemoved({ 0, Px(42), 0, 0 });
	const auto given = int(_given.size());
	const auto count = given + int(_found.size());
	if (!count) {
		empty(p, area, _query.isEmpty()
			? Word("Nobody yet", "Пока никого")
			: (_searchTimer.isActive() || _searchRequest)
			? Word("Searching...", "Ищу…")
			: Word("Nothing is found.", "Ничего не найдено."));
	}
	rows(p, area, count, Px(52), [&](int index, QRect row) {
		const auto fresh = (index >= given);
		const auto key = fresh ? _found[index - given] : _given[index];
		const auto size = Px(34);
		photo(
			p,
			QRect(
				row.x() + Px(8),
				row.y() + (row.height() - size) / 2,
				size,
				size),
			key);
		const auto i = _admins.find(key);
		const auto admin = (i != end(_admins));
		const auto owner = admin && i->second;
		const auto tester = Testers().contains(key);
		const auto test = Word("Tester", "Тестер");
		const auto full = (_sureAdmin == key)
			? Word("Sure?", "Точно?")
			: Word("Full admin", "Полная админка");
		const auto testWidth = buttonWidth(test) - Px(8);
		const auto fullWidth = buttonWidth(
			Word("Full admin", "Полная админка")) - Px(8);
		const auto name = row.marginsRemoved({
			Px(52),
			0,
			testWidth + fullWidth + Px(24),
			0 });
		nameWithMark(
			p,
			QRect(name.x(), row.y() + Px(7), name.width(), Px(20)),
			key,
			Entry(),
			13,
			false);
		label(
			p,
			QRect(name.x(), row.y() + Px(27), name.width(), Px(17)),
			u"ID "_q + KeyText(key),
			12,
			false,
			Ui::Sand::Sub());
		const auto high = Px(30);
		const auto y = row.y() + (row.height() - high) / 2;
		const auto right = row.x() + row.width() - Px(6);
		if (owner) {
			label(
				p,
				QRect(right - fullWidth, y, fullWidth, high),
				Word("Owner", "Владелец"),
				12,
				false,
				Ui::Sand::Sub(),
				Qt::AlignCenter);
			return;
		}
		const auto loader = LoaderFor(_session);
		const auto may = Demo()
			|| (loader && loader->channel && loader->channel->canAddAdmins());
		if (may) {
			button(
				p,
				QRect(right - fullWidth, y, fullWidth, high),
				full,
				admin || (_sureAdmin == key),
				kList + 2 * index,
				[=] {
					// It is a lot of trust, so the second press does it.
					if (_sureAdmin != key) {
						_sureAdmin = key;
						update(window());
						return;
					}
					_sureAdmin = 0;
					update(window());
					setAdmin(key, !admin);
				});
		}
		button(
			p,
			QRect(right - fullWidth - Px(6) - testWidth, y, testWidth, high),
			test,
			tester,
			kList + 2 * index + 1,
			[=] {
				_sureAdmin = 0;
				Post(
					_controller,
					(tester ? u"t- "_q : u"t+ "_q)
						+ KeyText(key)
						+ MetaLine(_session));
			});
	});
}

bool Desk::connected() const {
	const auto loader = LoaderFor(_session);
	return loader && loader->channel;
}

bool Desk::allowed() const {
	const auto loader = LoaderFor(_session);
	return loader && loader->channel && loader->channel->canPostMessages();
}

int Desk::newBugs() const {
	return int(_bugs.size());
}

void Desk::open(Page page) {
	if (_page == page) {
		return;
	}
	_page = page;
	_sure = false;
	_sureAdmin = 0;
	_scrolling.stop();
	_scroll = _scrollTo = 0;
	if (!_query.isEmpty()) {
		_search->setText(QString());
		_query = QString();
	}
	_found.clear();
	refreshRows();
	setFocus();
	place();
	_turn.stop();
	_turn.start([=] { update(window()); }, 0., 1., 180, anim::easeOutCubic);
	if (page == Page::Bugs) {
		loadBugs();
	} else if (page == Page::Team) {
		loadAdmins();
	}
}

void Desk::choose(uint64 key) {
	_chosen = key;
	const auto i = Current().find(key);
	_set = (i != end(Current())) ? i->second : Entry();
	_now = _set.empty() ? -1 : 0;
	showCaption();
}

void Desk::showCaption() {
	const auto now = _now;
	const auto title = (now >= 0) ? _set[now].title : QString();
	_now = -1; // The field tells about this change too.
	_caption->setText(title);
	_now = now;
	place();
}

// The first press adds a badge, one more press opens it or takes it away.
void Desk::press(DocumentId id) {
	const auto i = ranges::find(_set, id, &Given::mark);
	const auto index = int(i - begin(_set));
	if (i == end(_set)) {
		if (int(_set.size()) >= kMarks) {
			_controller->showToast(Ui::Sand::Word(
				"Three badges at most.",
				"Не больше трёх галочек."));
			return;
		}
		_set.push_back({ .mark = id });
		_now = int(_set.size()) - 1;
	} else if (index != _now) {
		_now = index;
	} else {
		_set.erase(i);
		_now = int(_set.size()) - 1;
	}
	showCaption();
}

void Desk::saveChosen() {
	if (!_chosen) {
		return;
	} else if (_set.empty()) {
		if (Current().contains(_chosen)) {
			takeChosen();
		}
		return;
	}
	Post(_controller, Write(_chosen, _set) + MetaLine(_session));
	if (allowed()) {
		_controller->showToast(Ui::Sand::Word("Done", "Готово"));
	}
	_found.erase(ranges::remove(_found, _chosen), end(_found));
	refreshRows();
}

void Desk::takeChosen() {
	const auto key = base::take(_chosen);
	_set.clear();
	_now = -1;
	if (key) {
		Post(_controller, u"- "_q + KeyText(key) + MetaLine(_session));
	}
	place();
}

void Desk::sendAll() {
	using Ui::Sand::Word;
	const auto text = _text->getLastText().trimmed();
	if (text.isEmpty()) {
		_text->setFocusFast();
		return;
	} else if (!_sure) {
		// One wrong press must not reach everybody.
		_sure = true;
		update(window());
		return;
	}
	Post(_controller, u"! "_q + text);
	if (!allowed()) {
		_sure = false;
		update(window());
		return; // The words stay, the reason is already shown.
	}
	_text->setText(QString());
	_sure = false;
	_controller->showToast(Word("Sent", "Отправлено"));
	update(window());
}

void Desk::refreshRows() {
	const auto query = _query.toLower();
	const auto bare = query.startsWith('@') ? query.mid(1) : query;
	const auto fits = [&](uint64 key, const QString &title) {
		const auto peer = _session->data().peerLoaded(PeerOf(key));
		return query.isEmpty()
			|| KeyText(key).contains(query)
			|| title.toLower().contains(query)
			|| (peer && (peer->name().toLower().contains(query)
				|| peer->username().toLower().contains(bare)));
	};
	_given.clear();
	if (_page == Page::Team) {
		for (const auto &[key, owner] : _admins) {
			if (fits(key, QString())) {
				_given.push_back(key);
			}
		}
		for (const auto key : Testers()) {
			if (!_admins.contains(key) && fits(key, QString())) {
				_given.push_back(key);
			}
		}
	} else {
		for (const auto &[key, entry] : Current()) {
			auto titles = QString();
			for (const auto &given : entry) {
				titles += given.title + ' ' + SandMarks::Name(given.mark) + ' ';
			}
			if (fits(key, titles)) {
				_given.push_back(key);
			}
		}
	}
	const auto has = [&](uint64 key) {
		return (_page == Page::Team)
			? (Testers().contains(key) || _admins.contains(key))
			: Current().contains(key);
	};
	_found.erase(ranges::remove_if(_found, has), end(_found));
	update();
}

// People and channels that Telegram finds, or the one with this number.
void Desk::search() {
	if (_searchRequest) {
		_session->api().request(base::take(_searchRequest)).cancel();
	}
	_found.clear();
	const auto people = (_page == Page::Team);
	const auto add = [=](PeerData *peer) {
		const auto key = peer ? KeyOf(peer) : 0;
		if (!key
			|| (people && !peer->isUser())
			|| ranges::contains(_found, key)) {
			return;
		}
		_found.push_back(key);
	};
	if (const auto key = ParseKey(_query)) {
		// A number alone may be a person or a channel that is known here.
		const auto channel = (key < (uint64(1) << 47))
			? _session->data().channelLoaded(ChannelId(key))
			: nullptr;
		if (channel && !_session->data().userLoaded(UserId(key))) {
			add(channel);
		} else if (!people || peerIsUser(PeerOf(key))) {
			_found.push_back(key);
		}
		refreshRows();
		return;
	}
	const auto name = PackName(_query);
	const auto text = name.startsWith('@') ? name.mid(1) : name;
	if (text.size() < 2) {
		refreshRows();
		return;
	}
	add(_session->data().peerByUsername(text));
	refreshRows();
	_searchRequest = _session->api().request(MTPcontacts_Search(
		MTP_flags(0),
		MTP_string(text),
		MTP_int(20)
	)).done(crl::guard(this, [=](const MTPcontacts_Found &result) {
		_searchRequest = 0;
		const auto &data = result.data();
		_session->data().processUsers(data.vusers());
		_session->data().processChats(data.vchats());
		for (const auto &list : { data.vmy_results(), data.vresults() }) {
			for (const auto &peer : list.v) {
				add(_session->data().peerLoaded(peerFromMTP(peer)));
			}
		}
		refreshRows();
	})).fail(crl::guard(this, [=] {
		_searchRequest = 0;
		update();
	})).send();
}

void Desk::loadBugs() {
	if (_bugsLoading) {
		return;
	}
	_bugsLoading = true;
	const auto done = [=](std::vector<Bug> &&list) {
		_bugs = std::move(list);
		_bugsLoading = false;
		update(window());
	};
	_session->api().request(MTPmessages_SearchGlobal(
		MTP_flags(0),
		MTPint(), // folder_id
		MTPInputChannel(),
		MTP_string("#sandgrambug"),
		MTP_inputMessagesFilterEmpty(),
		MTP_int(0), // min_date
		MTP_int(0), // max_date
		MTP_int(0), // offset_rate
		MTP_inputPeerEmpty(),
		MTP_int(0), // offset_id
		MTP_int(100)
	)).done(crl::guard(this, [=](const MTPmessages_Messages &result) {
		auto list = std::vector<Bug>();
		const auto closed = ClosedBugs();
		result.match([](const MTPDmessages_messagesNotModified &) {
		}, [&](const auto &data) {
			_session->data().processUsers(data.vusers());
			_session->data().processChats(data.vchats());
			for (const auto &message : data.vmessages().v) {
				message.match([&](const MTPDmessage &data) {
					const auto peer = _session->data().peerLoaded(
						peerFromMTP(data.vpeer_id()));
					if (!peer || data.is_out()) {
						return;
					}
					auto text = qs(data.vmessage());
					text.replace(
						u"#sandgrambug"_q,
						QString(),
						Qt::CaseInsensitive);
					const auto id = MsgId(data.vid().v);
					const auto key = QString::number(peer->id.value)
						+ '_'
						+ QString::number(id.bare);
					if (!closed.contains(key)) {
						list.push_back({
							.peer = peer,
							.id = id,
							.date = data.vdate().v,
							.text = text.simplified(),
						});
					}
				}, [](const auto &) {
				});
			}
		});
		done(std::move(list));
	})).fail(crl::guard(this, [=] {
		done({});
	})).send();
}

void Desk::showBug(const Bug &bug) {
	const auto controller = _controller;
	const auto peer = bug.peer;
	const auto id = bug.id;
	hideAnimated();
	controller->showPeerHistory(
		peer,
		Window::SectionShow::Way::ClearStack,
		id);
}

void Desk::closeBug(const Bug &bug) {
	constexpr auto kKept = 500;
	auto closed = ClosedBugs();
	closed.push_back(QString::number(bug.peer->id.value)
		+ '_'
		+ QString::number(bug.id.bare));
	while (closed.size() > kKept) {
		closed.removeFirst();
	}
	Stored().setValue(u"bugsClosed"_q, closed);
	const auto peer = bug.peer;
	const auto id = bug.id;
	_bugs.erase(ranges::remove_if(_bugs, [&](const Bug &one) {
		return (one.peer == peer) && (one.id == id);
	}), end(_bugs));
	update(window());
}

// The admins of the channel are the admins of Sandgram, so Telegram itself
// checks who may give badges and write to everyone.
void Desk::loadAdmins() {
	if (!qEnvironmentVariableIsEmpty("SANDGRAM_DEMO")) {
		_admins = { { uint64(1000), true }, { uint64(1002), false } };
		refreshRows();
		return;
	}
	const auto loader = LoaderFor(_session);
	if (_adminsRequest || !loader || !loader->channel) {
		return;
	}
	_adminsRequest = _session->api().request(MTPchannels_GetParticipants(
		loader->channel->inputChannel(),
		MTP_channelParticipantsAdmins(),
		MTP_int(0), // offset
		MTP_int(100),
		MTP_long(0) // hash
	)).done(crl::guard(this, [=](
			const MTPchannels_ChannelParticipants &result) {
		_adminsRequest = 0;
		result.match([&](const MTPDchannels_channelParticipants &data) {
			_session->data().processUsers(data.vusers());
			_admins.clear();
			for (const auto &participant : data.vparticipants().v) {
				participant.match([&](
						const MTPDchannelParticipantCreator &data) {
					_admins.emplace(uint64(data.vuser_id().v), true);
				}, [&](const MTPDchannelParticipantAdmin &data) {
					_admins.emplace(uint64(data.vuser_id().v), false);
				}, [](const auto &) {
				});
			}
		}, [](const MTPDchannels_channelParticipantsNotModified &) {
		});
		refreshRows();
	})).fail(crl::guard(this, [=] {
		_adminsRequest = 0;
	})).send();
}

void Desk::setAdmin(uint64 key, bool admin) {
	using Ui::Sand::Word;
	const auto loader = LoaderFor(_session);
	const auto user = _session->data().userLoaded(UserId(key));
	if (!loader || !loader->channel || !user) {
		return;
	}
	using Right = ChatAdminRight;
	const auto full = ChatAdminRightsInfo(Right::ChangeInfo
		| Right::PostMessages
		| Right::EditMessages
		| Right::DeleteMessages
		| Right::InviteByLinkOrAdd
		| Right::AddAdmins);
	const auto controller = _controller;
	const auto name = user->shortName();
	const auto done = [=, weak = QPointer<Desk>(this)] {
		controller->showToast(admin
			? Word(
				"Now %1 has the full admin panel",
				"Теперь у %1 полная админка").arg(name)
			: Word(
				"The admin panel is taken back",
				"Админка забрана"));
		if (const auto strong = weak.data()) {
			if (admin) {
				strong->_admins.emplace(key, false);
			} else {
				strong->_admins.remove(key);
			}
			strong->refreshRows();
		}
	};
	const auto save = SaveAdminCallback(
		controller->uiShow(),
		loader->channel,
		user,
		[=](ChatAdminRightsInfo, const std::optional<QString> &) { done(); },
		[=] {
			controller->showToast(Word(
				"Telegram did not let it. The person has to join the "
					"channel first.",
				"Telegram не разрешил. Пусть человек сначала "
					"подпишется на канал."));
		});
	save(
		admin ? ChatAdminRightsInfo() : full,
		admin ? full : ChatAdminRightsInfo(),
		std::nullopt);
}

void Desk::helpers() {
	const auto loader = LoaderFor(_session);
	if (!loader || !loader->channel) {
		return;
	}
	const auto controller = _controller;
	const auto channel = not_null<PeerData*>(loader->channel);
	hideAnimated();
	ParticipantsBoxController::Start(
		controller,
		channel,
		ParticipantsRole::Admins);
}

int Desk::scrollMax() const {
	return std::max(_full - _rowsRect.height(), 0);
}

void Desk::scrollBy(int delta, bool smooth) {
	const auto now = _scrolling.animating() ? _scrollTo : _scroll;
	_scrollTo = std::clamp(now + delta, 0, scrollMax());
	if (!smooth) {
		_scrolling.stop();
		_scroll = _scrollTo;
		update(_rowsRect);
		return;
	}
	_scrolling.start([=] {
		_scroll = int(base::SafeRound(_scrolling.value(_scrollTo)));
		update(_rowsRect);
	}, _scroll, _scrollTo, 160, anim::easeOutCubic);
}

void Desk::mousePressEvent(QMouseEvent *e) {
	if (_hiding || e->button() != Qt::LeftButton) {
		return;
	}
	_down = 0;
	for (auto i = _hits.size(); i != 0;) {
		const auto &one = _hits[--i];
		if (one.rect.contains(e->pos())) {
			_down = one.key;
			break;
		}
	}
	if (_down == 2 || _down == 4) {
		setFocus();
	}
	update(window());
}

void Desk::mouseMoveEvent(QMouseEvent *e) {
	auto found = (const Hit*)nullptr;
	for (auto i = _hits.size(); i != 0;) {
		const auto &one = _hits[--i];
		if (one.rect.contains(e->pos())) {
			found = &one;
			break;
		}
	}
	const auto key = found ? found->key : 0;
	if (_over == key) {
		return;
	}
	const auto was = std::exchange(_over, key);
	setCursor((found && found->callback && key != 1)
		? style::cur_pointer
		: style::cur_default);
	for (const auto &one : _hits) {
		if (one.key > 2 && (one.key == was || one.key == key)) {
			update(one.rect);
		}
	}
}

void Desk::mouseReleaseEvent(QMouseEvent *e) {
	const auto pressed = base::take(_down);
	if (!pressed || e->button() != Qt::LeftButton) {
		return;
	}
	update(window());
	for (auto i = _hits.size(); i != 0;) {
		const auto &one = _hits[--i];
		if (one.rect.contains(e->pos())) {
			if (one.key == pressed && one.callback) {
				const auto callback = one.callback;
				callback();
			}
			return;
		}
	}
}

void Desk::wheelEvent(QWheelEvent *e) {
	const auto exact = (e->pixelDelta().y() != 0);
	const auto delta = exact
		? e->pixelDelta().y()
		: (e->angleDelta().y() * Px(84) / 120);
	const auto point = e->position().toPoint();
	if (_rowsRect.contains(point)) {
		scrollBy(-delta, !exact);
	}
	e->accept();
}

void Desk::keyPressEvent(QKeyEvent *e) {
	if (e->key() == Qt::Key_Escape) {
		hideAnimated();
	}
}

void Desk::leaveEventHook(QEvent *e) {
	if (base::take(_over)) {
		update(window());
	}
	RpWidget::leaveEventHook(e);
}

void Desk::hideAnimated() {
	if (_hiding) {
		return;
	}
	const auto from = _appear.value(1.);
	_hiding = true;
	_below.forget();
	_searchTimer.cancel();
	place();
	if (hasFocus() || !QApplication::focusWidget()) {
		_controller->widget()->setInnerFocus();
	}
	_appear.start([=] {
		update();
		if (!_appear.animating()) {
			hide();
			deleteLater();
		}
	}, from, 0., 140, anim::easeOutCubic);
}

} // namespace

void Start(not_null<Main::Session*> session) {
	if (LoaderFor(session)) {
		return;
	}
	auto &list = Loaders();
	list.erase(
		ranges::remove_if(list, [](const std::unique_ptr<Loader> &loader) {
			return !loader->session.get();
		}),
		end(list));
	auto loader = std::make_unique<Loader>();
	loader->session = base::make_weak(session);
	list.push_back(std::move(loader));
	if (qEnvironmentVariableIsEmpty("SANDGRAM_DEMO")) {
		Refresh(session);
		Repeat(session);
	} else {
		// Invented records for the pictures, the network is closed there.
		const auto now = TimeId(QDateTime::currentSecsSinceEpoch());
		const auto &all = SandMarks::All();
		const auto write = [&](uint64 key, std::vector<Given> list) {
			return Write(key, list) + u"\n^1000"_q;
		};
		const auto till = QDate::currentDate().addMonths(1);
		auto records = std::vector<Record>{
			{ 7, now - 120, write(ParseKey(u"c2001"_q), {
				{ all[8], u"Новости Sandgram"_q } }) },
			{ 6, now - 3000, write(1002, {
				{ all[0], u"делает Sandgram"_q },
				{ all[1], QString(), till } }) },
			{ 5, now - 7200, u"t+ 1003\n^1000"_q },
			{ 4, now - 90000, u"! Пример сообщения для всех"_q },
			{ 3, now - 170000, write(1005, {
				{ all[3], u"проверяет сборки"_q, till } }) },
			{ 2, now - 260000, write(1004, {
				{ all[4], u"рисует Sandgram"_q },
				{ all[7], u"с первых версий"_q },
				{ all[6] } }) },
		};
		auto list = List();
		for (auto i = records.rbegin(); i != records.rend(); ++i) {
			Apply(list, i->text);
			ApplyTester(Testers(), i->text);
		}
		Current() = std::move(list);
		Journal() = std::move(records);
	}
}

std::vector<Given> Marks(not_null<const PeerData*> peer) {
	const auto &list = Current();
	const auto key = KeyOf(peer);
	const auto i = key ? list.find(key) : end(list);
	auto result = std::vector<Given>();
	if (i != end(list)) {
		for (const auto &given : i->second) {
			if (!Ended(given)) {
				result.push_back(given);
			}
		}
	}
	const auto user = result.empty() ? peer->asUser() : nullptr;
	if (user && Author(user)) {
		result.push_back({
			.mark = SandMarks::All().front(),
			.title = Ui::Sand::Word("makes Sandgram", "делает Sandgram"),
		});
	}
	return result;
}

// A badge is a bit lower than the line, as in Telegram.
static int Side(int height) {
	return (height * 82 + 50) / 100;
}

int Width(PeerData *peer, int height) {
	const auto count = peer ? int(Marks(peer).size()) : 0;
	return count * (Side(height) + Px(3)) + (count ? Px(2) : 0);
}

int Paint(
		QPainter &p,
		PeerData *peer,
		QPoint position,
		int height,
		QColor color) {
	if (!peer) {
		return 0;
	}
	const auto list = Marks(peer);
	const auto side = Side(height);
	const auto top = position.y() + (height - side) / 2.;
	auto left = position.x();
	for (const auto &given : list) {
		SandMarks::Paint(
			p,
			QRectF(left, top, side, side),
			given.mark,
			color);
		left += side + Px(3);
	}
	return list.empty() ? 0 : (left + Px(2) - position.x());
}

object_ptr<Ui::RpWidget> Card(
		not_null<QWidget*> parent,
		not_null<PeerData*> peer) {
	auto result = object_ptr<Ui::RpWidget>(parent.get());
	const auto raw = result.data();
	// A big badge, its name and who the person is, with a line between.
	const auto rowHeight = [](const auto &) { return Px(51); };
	const auto count = [=] {
		auto height = 0;
		for (const auto &given : Marks(peer)) {
			height += rowHeight(given);
		}
		raw->resize(raw->width(), height);
		raw->update();
	};
	count();
	Changes().events() | rpl::on_next(count, raw->lifetime());
	raw->paintRequest() | rpl::on_next([=] {
		auto p = QPainter(raw);
		p.setRenderHint(QPainter::Antialiasing);
		p.fillRect(raw->rect(), st::windowBg);
		auto top = 0;
		const auto side = Px(27);
		const auto left = Px(17);
		const auto x = Px(58);
		const auto available = std::max(0, raw->width() - x - Px(16));
		for (const auto &given : Marks(peer)) {
			const auto row = rowHeight(given);
			if (top) {
				auto color = Ui::Sand::Fg();
				color.setAlphaF(0.08);
				p.fillRect(
					Px(16),
					top,
					raw->width() - 2 * Px(16),
					std::max(Px(1), 1),
					color);
			}
			SandMarks::Paint(p, QRectF(left, top + (row - side) / 2., side, side),
				given.mark, Ui::Sand::Fg());
			auto about = given.title;
			if (given.till.isValid()) {
				about += (about.isEmpty() ? QString() : u", "_q)
					+ Ui::Sand::Word("till ", "до ")
					+ given.till.toString(u"dd.MM.yyyy"_q);
			}
			const auto line = [&](const QString &text, int offset, bool title) {
				p.setFont(PanelFont(title ? 14 : 13, title));
				p.setPen(title ? Ui::Sand::Fg() : Ui::Sand::Sub());
				p.drawText(QRect(x, top + offset, available, row),
					Qt::AlignLeft | Qt::AlignVCenter,
					p.fontMetrics().elidedText(text, Qt::ElideRight, available));
			};
			line(SandMarks::Name(given.mark), about.isEmpty() ? 0 : -Px(9), true);
			if (!about.isEmpty()) {
				line(about, Px(10), false);
			}
			top += row;
		}
	}, raw->lifetime());
	return result;
}

rpl::producer<bool> CardShown(not_null<PeerData*> peer) {
	return rpl::single(rpl::empty) | rpl::then(
		Changes().events()
	) | rpl::map([=] {
		return !Marks(peer).empty();
	});
}

bool Admin(not_null<Main::Session*> session) {
	static const auto Demo = !qEnvironmentVariableIsEmpty("SANDGRAM_DEMO");
	const auto user = session->user();
	const auto id = peerToUser(user->id).bare;
	const auto loader = LoaderFor(session);
	return Demo
		|| ranges::contains(kPanelUsers, uint64(id))
		|| !user->username().compare(
			QString::fromLatin1(kOwner),
			Qt::CaseInsensitive)
		|| (loader && loader->channel && loader->channel->canPostMessages());
}

void ShowPanel(not_null<Window::SessionController*> controller) {
	static auto Shown = QPointer<Desk>();
	if (Shown) {
		Shown->hideAnimated();
	}
	if (qEnvironmentVariableIsEmpty("SANDGRAM_DEMO")) {
		// The newest list, and what was waiting goes to everyone.
		Refresh(&controller->session());
	}
	controller->window().hideSettingsAndLayer();
	Shown = Ui::CreateChild<Desk>(
		controller->widget()->bodyWidget(),
		controller);
	controller->lifetime().add([desk = QPointer<Desk>(Shown)] {
		delete desk.data();
	});
}

void Report(not_null<Window::SessionController*> controller) {
	const auto text = u"#sandgrambug Sandgram "_q
		+ QString::fromLatin1(SandUpdate::kVersion)
		+ u", "_q
		+ QSysInfo::prettyProductName()
		+ '\n';
	QGuiApplication::clipboard()->setText(text);
	controller->showPeerByLink(Window::PeerByLinkInfo{
		.usernameOrId = QString::fromLatin1(kOwner),
		.text = text,
	});
}

} // namespace SandBadges
