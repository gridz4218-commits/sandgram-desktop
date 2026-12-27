/*
Sandgram: own check marks, visible only in Sandgram. By woyd (@alacud).
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#include "ui/effects/sand_badges.h"

#include "api/api_common.h"
#include "boxes/peers/edit_participants_box.h"
#include "core/application.h"
#include "dialogs/dialogs_key.h"
#include "data/data_chat_participant_status.h"
#include "inline_bots/bot_attach_web_view.h"
#include "window/window_session_controller_link_info.h"
#include <QtCore/QSysInfo>
#include <QtGui/QClipboard>
#include <QtGui/QGuiApplication>
#include "ui/effects/sand_update.h"
#include "styles/style_menu_icons.h"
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
#include "ui/abstract_button.h"
#include "ui/effects/sand.h"
#include "ui/layers/generic_box.h"
#include "ui/userpic_view.h"
#include "ui/vertical_list.h"
#include "ui/text/text_custom_emoji.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/fields/input_field.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_session_controller.h"
#include "styles/style_boxes.h"
#include "styles/style_layers.h"

#include <QtCore/QDate>
#include <QtCore/QDateTime>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QPointer>
#include <QtCore/QSettings>
#include <QtCore/QTimer>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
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
constexpr auto kPanelUsers = std::array{
	uint64(1441147724),
	uint64(7455532203),
	uint64(1400632244),
};
constexpr auto kOwner = "alacud";

// All the badges are messages of this public channel. The file on GitHub
// may name another one.
constexpr auto kChannel = "sandgram_badges";
constexpr auto kRefresh = 15 * 60 * 1000;
constexpr auto kPage = 100;
constexpr auto kPages = 20;
constexpr auto kTitleLimit = 40;

struct Entry {
	DocumentId mark = 0;
	QString title;
	QDate till; // Null is forever.

	friend inline bool operator==(const Entry&, const Entry&) = default;
};
using List = base::flat_map<uint64, Entry>;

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

constexpr auto kPlay = crl::time(760);
crl::time Played = 0;

[[nodiscard]] QPainterPath ParsePath(const char *commands) {
	auto result = QPainterPath();
	auto numbers = std::vector<double>();
	auto kind = QString();
	for (const auto &part : QString::fromLatin1(commands).split(' ')) {
		if (part == u"Z"_q) {
			result.closeSubpath();
		} else if (part[0].isLetter()) {
			kind = part;
		} else {
			numbers.push_back(part.toDouble());
			const auto &n = numbers;
			if (kind == u"C"_q && n.size() == 6) {
				result.cubicTo(n[0], n[1], n[2], n[3], n[4], n[5]);
				numbers.clear();
			} else if (kind != u"C"_q && n.size() == 2) {
				if (kind == u"M"_q) {
					result.moveTo(n[0], n[1]);
				} else {
					result.lineTo(n[0], n[1]);
				}
				numbers.clear();
			}
		}
	}
	return result;
}

// The drawing of the badge, 512 x 512.
[[nodiscard]] const std::vector<QPainterPath> &Shape() {
	static const auto Result = std::vector<QPainterPath>{
		ParsePath(
		"M 398.1 360.5 C 387.8 370.9 371 370.9 360.6 360.5 L 300.3 300.1 C "
		"284.1 303.8 266.4 299.3 253.8 286.6 C 242.8 275.7 241.8 257 242.3 "
		"243.5 C 242.4 242.5 242.8 241.5 243.5 240.7 L 245.7 238.5 C 246.5 "
		"237.7 247.6 237.3 248.7 237.3 C 249.8 237.3 250.9 237.7 251.6 "
		"238.5 L 278.9 265.9 C 280.5 267.5 283 267.5 284.6 265.9 L 303.8 "
		"246.6 C 305.4 245.1 305.4 242.5 303.8 241 L 276.5 213.6 C 275.7 "
		"212.8 275.3 211.7 275.3 210.6 C 275.3 209.5 275.7 208.5 276.5 "
		"207.7 L 278.7 205.5 C 279.4 204.7 280.4 204.3 281.5 204.2 C 295 "
		"203.7 313.5 204.8 324.5 215.7 C 337.1 228.4 341.6 246.2 337.8 "
		"262.4 L 398.1 322.9 C 408.5 333.3 408.5 350.1 398.1 360.5 Z M "
		"389.6 331.8 C 384.1 326.2 375 326.2 369.5 331.8 C 364 337.4 364 "
		"346.4 369.5 352 C 375 357.5 384 357.5 389.6 352 C 395.1 346.4 "
		"395.1 337.4 389.6 331.8 Z"),
		ParsePath(
		"M 297.1 311.1 L 277.2 367.4 C 274.8 374.2 268.7 379 261.5 379.6 C "
		"254.3 380.3 247.4 376.7 243.9 370.4 L 199.7 292.8 C 198.1 290 "
		"195.7 287.6 192.8 286 L 115.4 241.7 C 109.1 238.1 105.5 231.2 "
		"106.2 224 C 106.8 216.9 111.6 210.7 118.4 208.3 L 328 133.8 C "
		"334.7 131.4 342.2 133.1 347.2 138.2 C 352.2 143.2 353.9 150.7 "
		"351.5 157.4 L 332.7 210.5 C 332.2 209.9 331.6 209.3 331.1 208.7 C "
		"318.2 195.8 296.6 193.7 280.7 194.4 C 279.8 194.4 279.1 194.5 "
		"278.5 194.7 C 278 194.8 277.6 195 277.1 195.2 L 275.6 195.6 L "
		"271.3 198.5 L 269.1 200.7 L 267.4 202.8 L 266.1 205.2 L 265.3 "
		"207.9 L 265 210.6 L 265.3 213.4 L 266.1 216 L 267.4 218.4 L 269.1 "
		"220.6 L 292.3 243.8 L 281.4 254.7 L 258.2 231.5 L 256.1 229.8 L "
		"253.6 228.5 L 251 227.7 L 248.3 227.4 L 245.5 227.7 L 242.9 228.5 "
		"L 240.5 229.8 L 238.4 231.5 L 236.2 233.7 L 233.2 238 L 232.1 "
		"242.9 C 232.1 242.9 232.1 243 232.1 243.1 C 231.4 259 233.5 280.7 "
		"246.4 293.6 C 260.1 307.3 278.8 313 296.6 310.6 L 297.1 311.1 Z"),
	};
	return Result;
}

class OwnMark final : public Ui::Text::CustomEmoji {
public:
	explicit OwnMark(Fn<void()> update) : _update(std::move(update)) {
	}

	int width() override {
		return st::emojiSize + 2 * st::emojiPadding;
	}
	QString entityData() override {
		return Data::SerializeCustomEmojiId(kOwnMark);
	}
	void paint(QPainter &p, const Context &context) override;
	void unload() override {
	}
	bool ready() override {
		return true;
	}
	bool readyInDefaultState() override {
		return true;
	}

private:
	[[nodiscard]] QImage render(int size, float64 scale) const;

	const Fn<void()> _update;
	const std::shared_ptr<int> _alive = std::make_shared<int>(0);
	QImage _mask; // White on transparent.
	int _maskSize = 0;

};

QImage OwnMark::render(int size, float64 scale) const {
	auto result = QImage(
		QSize(size, size),
		QImage::Format_ARGB32_Premultiplied);
	result.fill(Qt::transparent);
	auto p = QPainter(&result);
	p.setRenderHint(QPainter::Antialiasing);
	auto bounds = QRectF();
	for (const auto &path : Shape()) {
		bounds = bounds.united(path.boundingRect());
	}
	const auto factor = size * scale / std::max(bounds.width(), bounds.height());
	p.translate(size / 2., size / 2.);
	p.scale(factor, factor);
	p.translate(-bounds.center());
	p.setPen(Qt::NoPen);
	p.setBrush(Qt::white);
	for (const auto &path : Shape()) {
		p.drawPath(path);
	}
	return result;
}

void OwnMark::paint(QPainter &p, const Context &context) {
	const auto ratio = style::DevicePixelRatio();
	const auto side = st::emojiSize + st::emojiPadding;
	const auto size = side * ratio;
	if (_maskSize != size) {
		_maskSize = size;
		_mask = render(size, 0.98);
	}
	const auto passed = crl::now() - Played;
	const auto playing = Played && (passed >= 0) && (passed < kPlay);
	const auto position = context.position;
	if (!playing) {
		auto image = _mask;
		auto q = QPainter(&image);
		q.setCompositionMode(QPainter::CompositionMode_SourceIn);
		q.fillRect(image.rect(), context.textColor);
		q.end();
		image.setDevicePixelRatio(ratio);
		p.drawImage(position, image);
		return;
	}
	const auto progress = passed / float64(kPlay);
	const auto away = (progress < 0.35)
		? anim::easeOutCubic(1., progress / 0.35)
		: (1. - anim::easeOutCubic(1., (progress - 0.35) / 0.65));
	const auto center = QPointF(position) + QPointF(side, side) / 2.;
	const auto dot = 1. / ratio;
	auto seed = uint32(7);
	const auto random = [&] {
		seed = seed * 1664525u + 1013904223u;
		return (seed >> 8) / float64(1 << 24);
	};
	const auto was = p.opacity();
	for (auto y = 0; y != size; ++y) {
		const auto line = reinterpret_cast<const QRgb*>(
			_mask.constScanLine(y));
		for (auto x = 0; x != size; ++x) {
			const auto a = random(), b = random(), c = random();
			const auto alpha = qAlpha(line[x]);
			if (alpha < 40) {
				continue;
			}
			const auto dx = (x + 0.5) / ratio - side / 2.;
			const auto dy = (y + 0.5) / ratio - side / 2.;
			const auto turn = away * (0.9 + a);
			const auto far1 = 1. + away * (0.2 + b * 0.9);
			const auto cos = std::cos(turn) * far1;
			const auto sin = std::sin(turn) * far1;
			p.setOpacity(was * (alpha / 255.) * (1. - away * c * 0.6));
			p.fillRect(
				QRectF(
					center.x() + dx * cos - dy * sin - dot / 2.,
					center.y() + dx * sin + dy * cos - dot / 2.,
					dot,
					dot),
				context.textColor);
		}
	}
	p.setOpacity(was);
	if (_update) {
		const auto guard = std::weak_ptr<int>(_alive);
		QTimer::singleShot(16, QCoreApplication::instance(), [=] {
			if (guard.lock()) {
				_update();
			}
		});
	}
}

[[nodiscard]] QSettings Stored() {
	return QSettings(u"woyd"_q, u"Sandgram"_q);
}

// "+ user mark title" gives a mark, "- user" takes it back.
[[nodiscard]] QString Meta(const QString &text, QChar sign) {
	const auto lines = text.trimmed().split('\n');
	for (const auto &part : lines.mid(1).join(' ').split(' ')) {
		if (part.startsWith(sign)) {
			return part.mid(1);
		}
	}
	return QString();
}

void Apply(List &list, const QString &text) {
	const auto parts = text.trimmed().section('\n', 0, 0).split(
		' ',
		Qt::SkipEmptyParts);
	if (parts.size() < 2) {
		return;
	}
	const auto user = parts[1].toULongLong();
	if (!user) {
		return;
	} else if (parts[0] == u"-"_q) {
		list.remove(user);
	} else if (parts[0] == u"+"_q && parts.size() > 2) {
		if (const auto mark = parts[2].toULongLong()) {
			list[user] = Entry{
				.mark = mark,
				.title = QStringList(parts.mid(3)).join(' ').left(kTitleLimit),
				.till = QDate::fromString(Meta(text, '~'), u"yyyyMMdd"_q),
			};
		}
	}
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

[[nodiscard]] bool Ended(const Entry &entry) {
	return entry.till.isValid() && (entry.till < QDate::currentDate());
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

void Notify(uint64 id) {
	for (const auto &loader : Loaders()) {
		if (const auto session = loader->session.get()) {
			if (const auto user = session->data().userLoaded(UserId(id))) {
				session->changes().peerUpdated(
					user,
					Data::PeerUpdate::Flag::EmojiStatus);
				session->data().history(user)->updateChatListEntry();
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
		lines.push_back(u"+ %1 %2 %3"_q
			.arg(id)
			.arg(entry.mark)
			.arg(entry.title)
			+ (entry.till.isValid()
				? (u"\n~"_q + entry.till.toString(u"yyyyMMdd"_q))
				: QString()));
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

void Resolve(not_null<Main::Session*> session, const QString &username) {
	const auto loader = LoaderFor(session);
	if (!loader || username.isEmpty()) {
		return;
	}
	if (loader->channel && loader->username == username) {
		loader->records.clear();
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
			|| (Trusted()
				&& Trusted() != peerToChannel(channel->id).bare)) {
			Replace(WithPending(Fixed()));
			return;
		}
		loader->channel = channel;
		loader->records.clear();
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

// The marks of one emoji pack, a click chooses one.
class Picker final : public Ui::RpWidget {
public:
	Picker(QWidget *parent, not_null<Main::Session*> session);

	void show(const std::vector<not_null<DocumentData*>> &list);
	[[nodiscard]] DocumentId chosen() const {
		return _chosen;
	}
	void choose(DocumentId id) {
		if (id && !ranges::contains(_ids, id)) {
			_ids.insert(begin(_ids), id);
			_emoji.insert(
				begin(_emoji),
				_session->data().customEmojiManager().create(
					id,
					[=] { update(); }));
			resizeToWidth(width());
		}
		_chosen = id;
		update();
	}
	void setChanged(Fn<void()> callback) {
		_changed = std::move(callback);
	}

protected:
	int resizeGetHeight(int newWidth) override;
	void paintEvent(QPaintEvent *e) override;
	void mousePressEvent(QMouseEvent *e) override;

private:
	[[nodiscard]] static int Cell() {
		return style::ConvertScale(38);
	}

	const not_null<Main::Session*> _session;
	std::vector<DocumentId> _ids;
	std::vector<std::unique_ptr<Ui::Text::CustomEmoji>> _emoji;
	DocumentId _chosen = 0;
	Fn<void()> _changed;

};

Picker::Picker(QWidget *parent, not_null<Main::Session*> session)
: RpWidget(parent)
, _session(session) {
	setCursor(style::cur_pointer);
}

void Picker::show(const std::vector<not_null<DocumentData*>> &list) {
	constexpr auto kLimit = 60;
	_ids.clear();
	_emoji.clear();
	_ids.push_back(kOwnMark);
	_emoji.push_back(MakeOwnMark([=] { update(); }));
	for (const auto &document : list) {
		if (int(_ids.size()) == kLimit) {
			break;
		}
		_ids.push_back(document->id);
		_emoji.push_back(_session->data().customEmojiManager().create(
			document,
			[=] { update(); }));
	}
	_chosen = _ids.front();
	resizeToWidth(width());
	update();
	if (_changed) {
		_changed();
	}
}

int Picker::resizeGetHeight(int newWidth) {
	const auto columns = std::max(newWidth / Cell(), 1);
	return ((int(_ids.size()) + columns - 1) / columns) * Cell();
}

void Picker::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	const auto columns = std::max(width() / Cell(), 1);
	const auto size = Ui::Text::AdjustCustomEmojiSize(st::emojiSize);
	const auto now = crl::now();
	for (auto i = 0; i != int(_ids.size()); ++i) {
		const auto cell = QRect(
			(i % columns) * Cell(),
			(i / columns) * Cell(),
			Cell(),
			Cell());
		if (_ids[i] == _chosen) {
			Ui::Sand::PaintPanel(
				p,
				cell,
				Ui::Sand::Hover(),
				style::ConvertScale(10));
		}
		_emoji[i]->paint(p, {
			.textColor = Ui::Sand::Fg(),
			.now = now,
			.position = cell.topLeft() + QPoint(
				(Cell() - size) / 2,
				(Cell() - size) / 2),
		});
	}
}

void Picker::mousePressEvent(QMouseEvent *e) {
	const auto columns = std::max(width() / Cell(), 1);
	const auto column = e->pos().x() / Cell();
	const auto index = (e->pos().y() / Cell()) * columns + column;
	if (column < columns && index >= 0 && index < int(_ids.size())) {
		_chosen = _ids[index];
		update();
		if (_changed) {
			_changed();
		}
	}
}

[[nodiscard]] std::vector<not_null<DocumentData*>> Installed(
		not_null<Main::Session*> session) {
	// Check marks go first.
	const auto marks = QStringList{
		QString::fromUtf8("\xE2\x9C\x85"),
		QString::fromUtf8("\xE2\x9C\x94"),
		QString::fromUtf8("\xE2\x98\x91"),
	};
	auto first = std::vector<not_null<DocumentData*>>();
	auto other = std::vector<not_null<DocumentData*>>();
	const auto &stickers = session->data().stickers();
	for (const auto id : stickers.emojiSetsOrder()) {
		const auto i = stickers.sets().find(id);
		if (i == end(stickers.sets())) {
			continue;
		}
		for (const auto &document : i->second->stickers) {
			const auto sticker = document->sticker();
			const auto mark = sticker && ranges::any_of(
				marks,
				[&](const QString &value) {
					return sticker->alt.startsWith(value);
				});
			(mark ? first : other).push_back(document);
		}
	}
	first.insert(end(first), begin(other), end(other));
	return first;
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
		controller->showToast(Ui::Sand::Word(
			"Saved here. The others will see it when the channel is ready.",
			"Сохранил у тебя. Другие увидят, когда подключим канал."));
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

void SendPending(not_null<Window::SessionController*> controller) {
	const auto waiting = Pending();
	Stored().remove(u"badgesPending"_q);
	for (const auto &line : waiting) {
		Post(controller, line);
	}
}

// One press makes the public channel, then everyone sees the badges.
void MakeChannel(
		not_null<Window::SessionController*> controller,
		Fn<void()> done) {
	using Flag = MTPchannels_CreateChannel::Flag;
	const auto session = &controller->session();
	const auto fail = [=](const MTP::Error &error) {
		controller->showToast(Ui::Sand::Word(
			"Telegram refused: ",
			"Telegram отказал: ") + error.type());
	};
	session->api().request(MTPchannels_CreateChannel(
		MTP_flags(Flag::f_broadcast),
		MTP_string("Sandgram badges"),
		MTP_string("Badges of Sandgram. Do not delete the messages."),
		MTPInputGeoPoint(), // geo_point
		MTPstring(), // address
		MTP_int(0) // ttl_period
	)).done([=](const MTPUpdates &result) {
		session->api().applyUpdates(result);
		auto channel = (ChannelData*)nullptr;
		const auto look = [&](const MTPVector<MTPChat> &chats) {
			for (const auto &chat : chats.v) {
				if (const auto peer = session->data().processChat(chat)) {
					channel = peer->asChannel();
				}
			}
		};
		result.match([&](const MTPDupdates &data) {
			look(data.vchats());
		}, [&](const MTPDupdatesCombined &data) {
			look(data.vchats());
		}, [](const auto &) {
		});
		if (!channel) {
			return;
		}
		const auto name = QString::fromLatin1(kChannel);
		const auto raw = not_null<ChannelData*>(channel);
		session->api().request(MTPchannels_UpdateUsername(
			raw->inputChannel(),
			MTP_string(name)
		)).done([=] {
			raw->setName(raw->name(), name);
			if (const auto loader = LoaderFor(session)) {
				loader->username = name;
				loader->channel = raw;
			}
			SendPending(controller);
			controller->showToast(Ui::Sand::Word(
				"Done, now everyone sees the badges",
				"Готово, теперь значки видят все"));
			done();
		}).fail(fail).send();
	}).fail(fail).send();
}

[[nodiscard]] int Px(int value) {
	return style::ConvertScale(value);
}

[[nodiscard]] QFont PanelFont(int size, bool bold) {
	auto result = (bold ? st::semiboldFont : st::normalFont)->f;
	result.setPixelSize(Px(size));
	return result;
}

void PaintPhoto(QPainter &p, QRect rect, UserData *user, uint64 id) {
	if (user) {
		auto view = Ui::PeerUserpicView();
		const auto ratio = style::DevicePixelRatio();
		p.drawImage(
			rect,
			PeerData::GenerateUserpicImage(user, view, rect.width() * ratio));
	} else {
		Ui::Sand::PaintUserpic(p, rect, QString::number(id));
	}
}

// How the others will see the badge.
class Preview final : public Ui::RpWidget {
public:
	Preview(QWidget *parent, not_null<Main::Session*> session)
	: RpWidget(parent)
	, _session(session) {
	}

	void set(uint64 id, DocumentId mark, const QString &title) {
		if (_markId != mark) {
			_markId = mark;
			_mark = mark
				? _session->data().customEmojiManager().create(
					mark,
					[=] { update(); })
				: nullptr;
		}
		_id = id;
		_title = title;
		update();
	}

protected:
	int resizeGetHeight(int newWidth) override {
		return Px(124);
	}

	void paintEvent(QPaintEvent *e) override {
		auto p = QPainter(this);
		Ui::Sand::PaintPanel(p, rect(), Ui::Sand::Panel(), Px(18));
		const auto user = _id
			? _session->data().userLoaded(UserId(_id))
			: nullptr;
		const auto size = Px(52);
		PaintPhoto(
			p,
			QRect((width() - size) / 2, Px(12), size, size),
			user,
			_id);
		p.setFont(PanelFont(15, true));
		p.setPen(Ui::Sand::Fg());
		const auto metrics = p.fontMetrics();
		const auto name = metrics.elidedText(
			user
				? user->name()
				: _id
				? QString::number(_id)
				: Ui::Sand::Word("Who is it?", "Кому выдаём?"),
			Qt::ElideRight,
			width() - Px(70));
		const auto wide = metrics.horizontalAdvance(name);
		const auto mark = _mark ? (_mark->width() + Px(4)) : 0;
		const auto left = (width() - wide - mark) / 2;
		const auto line = QRect(left, Px(70), wide + mark, Px(22));
		p.drawText(line, Qt::AlignLeft | Qt::AlignVCenter, name);
		if (_mark) {
			_mark->paint(p, {
				.textColor = Ui::Sand::Fg(),
				.now = crl::now(),
				.position = QPoint(
					left + wide + Px(4),
					line.y() + (line.height() - _mark->width()) / 2),
			});
		}
		p.setFont(PanelFont(12, false));
		p.setPen(Ui::Sand::Sub());
		p.drawText(
			QRect(0, Px(94), width(), Px(18)),
			Qt::AlignCenter,
			_title.isEmpty()
				? Ui::Sand::Word("no caption", "без подписи")
				: _title);
	}

private:
	const not_null<Main::Session*> _session;
	std::unique_ptr<Ui::Text::CustomEmoji> _mark;
	DocumentId _markId = 0;
	uint64 _id = 0;
	QString _title;

};

// Everyone who has a badge, a press on the right side takes it away.
class Issued final : public Ui::RpWidget {
public:
	Issued(
		QWidget *parent,
		not_null<Main::Session*> session,
		Fn<void(uint64)> remove,
		Fn<void(uint64)> edit = nullptr,
		bool testers = false)
	: RpWidget(parent)
	, _session(session)
	, _remove(std::move(remove))
	, _edit(std::move(edit))
	, _testers(testers) {
		setMouseTracking(true);
		refresh();
	}

	void search(const QString &text) {
		_query = text.trimmed().toLower();
		refresh();
	}

	void refresh() {
		_rows.clear();
		if (_testers) {
			for (const auto id : Testers()) {
				_rows.push_back({ .id = id });
			}
			resizeToWidth(width());
			update();
			return;
		}
		for (const auto &[id, entry] : Current()) {
			const auto user = _session->data().userLoaded(UserId(id));
			if (!_query.isEmpty()
				&& !QString::number(id).contains(_query)
				&& !entry.title.toLower().contains(_query)
				&& !(user && (user->name().toLower().contains(_query)
					|| user->username().toLower().contains(_query)))) {
				continue;
			}
			_rows.push_back({
				.id = id,
				.title = Ended(entry)
					? Ui::Sand::Word("ended", "срок вышел")
					: entry.till.isValid()
					? (entry.title
						+ (entry.title.isEmpty() ? QString() : u", "_q)
						+ Ui::Sand::Word("till ", "до ")
						+ entry.till.toString(u"dd.MM.yyyy"_q))
					: entry.title,
				.mark = _session->data().customEmojiManager().create(
					entry.mark,
					[=] { update(); }),
			});
		}
		resizeToWidth(width());
		update();
	}

protected:
	int resizeGetHeight(int newWidth) override {
		return Row() * std::max(int(_rows.size()), 1);
	}

	void paintEvent(QPaintEvent *e) override {
		auto p = QPainter(this);
		Ui::Sand::PaintPanel(p, rect(), Ui::Sand::Panel(), Px(18));
		if (_rows.empty()) {
			p.setFont(PanelFont(13, false));
			p.setPen(Ui::Sand::Sub());
			p.drawText(
				rect(),
				Qt::AlignCenter,
				Ui::Sand::Word("Nobody yet", "Пока никому"));
			return;
		}
		for (auto i = 0; i != int(_rows.size()); ++i) {
			const auto &row = _rows[i];
			const auto user = _session->data().userLoaded(UserId(row.id));
			const auto top = i * Row();
			const auto size = Px(32);
			PaintPhoto(
				p,
				QRect(Px(10), top + (Row() - size) / 2, size, size),
				user,
				row.id);
			const auto left = Px(52);
			const auto area = button(i);
			p.setFont(PanelFont(13, true));
			p.setPen(Ui::Sand::Fg());
			const auto metrics = p.fontMetrics();
			const auto name = metrics.elidedText(
				user ? user->name() : QString::number(row.id),
				Qt::ElideRight,
				area.x() - left - Px(34));
			p.drawText(
				QRect(left, top + Px(6), area.x() - left, Px(18)),
				Qt::AlignLeft | Qt::AlignVCenter,
				name);
			if (row.mark) {
				row.mark->paint(p, {
					.textColor = Ui::Sand::Fg(),
					.now = crl::now(),
					.position = QPoint(
						left + metrics.horizontalAdvance(name) + Px(4),
						top + Px(15) - row.mark->width() / 2),
				});
			}
			p.setFont(PanelFont(11, false));
			p.setPen(Ui::Sand::Sub());
			p.drawText(
				QRect(left, top + Px(24), area.x() - left, Px(16)),
				Qt::AlignLeft | Qt::AlignVCenter,
				QString::number(row.id)
					+ (row.title.isEmpty() ? QString() : (u", "_q + row.title)));
			Ui::Sand::PaintPanel(p, area, Ui::Sand::Hover());
			p.setFont(PanelFont(12, true));
			p.setPen(Ui::Sand::Fg());
			p.drawText(
				area,
				Qt::AlignCenter,
				Ui::Sand::Word("Take", "Снять"));
		}
	}

	void mouseMoveEvent(QMouseEvent *e) override {
		setCursor((find(e->pos()) >= 0)
			? style::cur_pointer
			: style::cur_default);
	}

	void mousePressEvent(QMouseEvent *e) override {
		const auto index = find(e->pos());
		if (index >= 0) {
			_remove(_rows[index].id);
			return;
		}
		const auto line = e->pos().y() / Row();
		if (_edit && line >= 0 && line < int(_rows.size())) {
			_edit(_rows[line].id);
		}
	}

private:
	struct Line {
		uint64 id = 0;
		QString title;
		std::unique_ptr<Ui::Text::CustomEmoji> mark;
	};

	[[nodiscard]] static int Row() {
		return Px(46);
	}
	[[nodiscard]] QRect button(int index) const {
		const auto wide = Px(66), high = Px(28);
		return QRect(
			width() - Px(10) - wide,
			index * Row() + (Row() - high) / 2,
			wide,
			high);
	}
	[[nodiscard]] int find(QPoint point) const {
		const auto index = point.y() / Row();
		return (index >= 0
			&& index < int(_rows.size())
			&& button(index).contains(point))
			? index
			: -1;
	}

	const not_null<Main::Session*> _session;
	const Fn<void(uint64)> _remove;
	const Fn<void(uint64)> _edit;
	const bool _testers = false;
	QString _query;
	std::vector<Line> _rows;

};

// For how long: forever, a week, a month, a year.
class Term final : public Ui::RpWidget {
public:
	explicit Term(QWidget *parent) : RpWidget(parent) {
		setCursor(style::cur_pointer);
	}

	void set(QDate till) {
		_fixed = till;
		_chosen = till.isValid() ? -1 : 0;
		update();
	}
	[[nodiscard]] QDate till() const {
		const auto today = QDate::currentDate();
		switch (_chosen) {
		case 1: return today.addDays(7);
		case 2: return today.addMonths(1);
		case 3: return today.addYears(1);
		case -1: return _fixed;
		}
		return QDate();
	}

protected:
	int resizeGetHeight(int newWidth) override {
		return Px(48);
	}
	void paintEvent(QPaintEvent *e) override {
		auto p = QPainter(this);
		p.setFont(PanelFont(12, true));
		for (auto i = 0; i != 4; ++i) {
			const auto area = cell(i);
			Ui::Sand::PaintPanel(
				p,
				area,
				(i == _chosen) ? Ui::Sand::Accent() : Ui::Sand::Panel());
			p.setPen((i == _chosen) ? Ui::Sand::OnAccent() : Ui::Sand::Fg());
			p.drawText(area, Qt::AlignCenter, text(i));
		}
	}
	void mousePressEvent(QMouseEvent *e) override {
		for (auto i = 0; i != 4; ++i) {
			if (cell(i).contains(e->pos())) {
				_chosen = i;
				update();
			}
		}
	}

private:
	[[nodiscard]] QRect cell(int index) const {
		const auto gap = Px(6);
		const auto wide = (width() - 3 * gap) / 4;
		return QRect(index * (wide + gap), Px(12), wide, Px(32));
	}
	[[nodiscard]] static QString text(int index) {
		using Ui::Sand::Word;
		switch (index) {
		case 1: return Word("Week", "Неделя");
		case 2: return Word("Month", "Месяц");
		case 3: return Word("Year", "Год");
		}
		return Word("Forever", "Навсегда");
	}

	int _chosen = 0;
	QDate _fixed;

};

void GiveBox(
		not_null<Ui::GenericBox*> box,
		not_null<Window::SessionController*> controller,
		uint64 edit) {
	using Ui::Sand::Word;
	const auto session = &controller->session();
	box->setTitle(rpl::single(edit
		? Word("Change the badge", "Изменить значок")
		: Word("Give a badge", "Выдать значок")));
	const auto preview = box->addRow(object_ptr<Preview>(box, session));
	Ui::AddSkip(box->verticalLayout());
	const auto user = box->addRow(object_ptr<Ui::InputField>(
		box,
		st::defaultInputField,
		rpl::single(Word("ID or @username", "ID или @имя"))));
	const auto title = box->addRow(object_ptr<Ui::InputField>(
		box,
		st::defaultInputField,
		rpl::single(Word("Caption", "Подпись, например «Автор»"))));
	const auto pack = box->addRow(object_ptr<Ui::InputField>(
		box,
		st::defaultInputField,
		rpl::single(Word(
			"Another badge: link to a pack and Enter",
			"Другой значок: ссылка на пак и Enter"))));
	const auto picker = box->addRow(object_ptr<Picker>(box, session));

	const auto id = [=]() -> uint64 {
		const auto text = user->getLastText().trimmed();
		if (const auto value = text.toULongLong()) {
			return value;
		}
		const auto name = text.startsWith('@') ? text.mid(1) : text;
		const auto peer = name.isEmpty()
			? nullptr
			: session->data().peerByUsername(name);
		const auto found = peer ? peer->asUser() : nullptr;
		return found ? peerToUser(found->id).bare : 0;
	};
	const auto caption = [=] {
		return title->getLastText().simplified().left(kTitleLimit);
	};
	const auto refresh = [=] {
		preview->set(id(), picker->chosen(), caption());
	};
	picker->setChanged(refresh);
	user->changes() | rpl::on_next(refresh, user->lifetime());
	title->changes() | rpl::on_next(refresh, title->lifetime());
	picker->show(Installed(session));

	pack->submits() | rpl::on_next([=] {
		const auto name = PackName(pack->getLastText());
		if (name.isEmpty()) {
			picker->show(Installed(session));
			return;
		}
		const auto weak = QPointer<Picker>(picker);
		session->api().request(MTPmessages_GetStickerSet(
			MTP_inputStickerSetShortName(MTP_string(name)),
			MTP_int(0) // hash
		)).done([=](const MTPmessages_StickerSet &result) {
			result.match([&](const MTPDmessages_stickerSet &data) {
				auto list = std::vector<not_null<DocumentData*>>();
				for (const auto &item : data.vdocuments().v) {
					const auto document = session->data().processDocument(
						item);
					if (document->sticker()) {
						list.push_back(document);
					}
				}
				if (weak && !list.empty()) {
					weak->show(list);
				}
			}, [](const MTPDmessages_stickerSetNotModified &) {
			});
		}).fail([=] {
			controller->showToast(Word(
				"There is no such pack.",
				"Такой пак не найден."));
		}).send();
	}, pack->lifetime());

	const auto term = box->addRow(object_ptr<Term>(box));
	if (edit) {
		const auto i = Current().find(edit);
		user->setText(QString::number(edit));
		if (i != end(Current())) {
			title->setText(i->second.title);
			term->set(i->second.till);
			picker->choose(i->second.mark);
		}
	}
	refresh();

	box->addButton(rpl::single(edit ? Word("Save", "Сохранить") : Word("Give", "Выдать")), [=] {
		const auto value = id();
		if (!value) {
			user->showError();
			return;
		} else if (!picker->chosen()) {
			pack->showError();
			return;
		}
		Post(controller, u"+ %1 %2 %3"_q
			.arg(value)
			.arg(picker->chosen())
			.arg(caption())
			+ MetaLine(session, term->till()));
		controller->showToast(Word("Done", "Готово"));
		box->closeBox();
	});
	box->addButton(tr::lng_close(), [=] { box->closeBox(); });
	box->setFocusCallback([=] { user->setFocusFast(); });
}

void AllBox(
		not_null<Ui::GenericBox*> box,
		not_null<Window::SessionController*> controller) {
	using Ui::Sand::Word;
	const auto session = &controller->session();
	box->setTitle(rpl::single(Word("All badges", "Все значки")));
	const auto search = box->addRow(object_ptr<Ui::InputField>(
		box,
		st::defaultInputField,
		rpl::single(Word("Name, ID or caption", "Имя, ID или подпись"))));
	const auto issued = box->lifetime().make_state<QPointer<Issued>>();
	const auto refresh = [=] {
		if (const auto raw = issued->data()) {
			crl::on_main(raw, [=] { raw->refresh(); });
		}
	};
	*issued = box->addRow(
		object_ptr<Issued>(box, session, [=](uint64 value) {
			Post(controller, u"- %1"_q.arg(value) + MetaLine(session));
			refresh();
		}, [=](uint64 value) {
			box->closeBox();
			controller->show(Box(GiveBox, controller, value));
		}),
		st::boxRowPadding + style::margins(0, Px(12), 0, 0));
	search->changes() | rpl::on_next([=] {
		if (const auto raw = issued->data()) {
			raw->search(search->getLastText());
		}
	}, search->lifetime());
	box->addButton(tr::lng_close(), [=] { box->closeBox(); });
	box->setFocusCallback([=] { search->setFocusFast(); });
}

void AnnounceBox(
		not_null<Ui::GenericBox*> box,
		not_null<Window::SessionController*> controller) {
	using Ui::Sand::Word;
	box->setTitle(rpl::single(Word("Message for everyone", "Сообщение всем")));
	box->addRow(object_ptr<Ui::FlatLabel>(
		box,
		Word(
			"Everyone who has Sandgram sees it once, within 15 minutes.",
			"Его один раз увидят все, у кого Sandgram, в течение 15 минут."),
		st::boxLabel));
	const auto field = box->addRow(object_ptr<Ui::InputField>(
		box,
		st::newGroupDescription,
		Ui::InputField::Mode::MultiLine,
		rpl::single(Word("Text", "Текст"))));
	field->setMaxLength(1000);
	box->addButton(rpl::single(Word("Send", "Отправить")), [=] {
		const auto text = field->getLastText().trimmed();
		if (text.isEmpty()) {
			field->showError();
			return;
		}
		Post(controller, u"! "_q + text);
		controller->showToast(Word("Sent", "Отправлено"));
		box->closeBox();
	});
	box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
	box->setFocusCallback([=] { field->setFocusFast(); });
}

void TestersBox(
		not_null<Ui::GenericBox*> box,
		not_null<Window::SessionController*> controller) {
	using Ui::Sand::Word;
	const auto session = &controller->session();
	box->setTitle(rpl::single(Word("Testers", "Тестеры")));
	box->addRow(object_ptr<Ui::FlatLabel>(
		box,
		Word(
			"They get versions marked as a pre-release on GitHub.",
			"Они получают версии с пометкой «pre-release» на GitHub раньше всех."),
		st::boxLabel));
	const auto user = box->addRow(object_ptr<Ui::InputField>(
		box,
		st::defaultInputField,
		rpl::single(Word("ID", "ID человека"))));
	const auto issued = box->lifetime().make_state<QPointer<Issued>>();
	const auto refresh = [=] {
		if (const auto raw = issued->data()) {
			crl::on_main(raw, [=] { raw->refresh(); });
		}
	};
	*issued = box->addRow(
		object_ptr<Issued>(box, session, [=](uint64 value) {
			Post(controller, u"t- %1"_q.arg(value) + MetaLine(session));
			refresh();
		}, nullptr, true),
		st::boxRowPadding + style::margins(0, Px(12), 0, 0));
	const auto add = [=] {
		const auto value = user->getLastText().trimmed().toULongLong();
		if (!value) {
			user->showError();
			return;
		}
		Post(controller, u"t+ %1"_q.arg(value) + MetaLine(session));
		user->setText(QString());
		refresh();
	};
	user->submits() | rpl::on_next(add, user->lifetime());
	box->addButton(rpl::single(Word("Add", "Добавить")), add);
	box->addButton(tr::lng_close(), [=] { box->closeBox(); });
	box->setFocusCallback([=] { user->setFocusFast(); });
}

[[nodiscard]] QString NameOf(not_null<Main::Session*> session, uint64 id) {
	const auto user = id ? session->data().userLoaded(UserId(id)) : nullptr;
	return user ? user->name() : id ? QString::number(id) : QString();
}

void JournalBox(
		not_null<Ui::GenericBox*> box,
		not_null<Window::SessionController*> controller) {
	using Ui::Sand::Word;
	constexpr auto kShown = 100;
	const auto session = &controller->session();
	box->setTitle(rpl::single(Word("Journal", "Журнал")));
	auto shown = 0;
	for (const auto &record : Journal()) {
		const auto parts = record.text.trimmed().section('\n', 0, 0).split(
			' ',
			Qt::SkipEmptyParts);
		if (parts.isEmpty() || shown == kShown) {
			continue;
		}
		const auto who = NameOf(session, (parts.size() > 1)
			? parts[1].toULongLong()
			: 0);
		const auto what = (parts[0] == u"+"_q)
			? (Word("Badge: ", "Выдан значок: ") + who)
			: (parts[0] == u"-"_q)
			? (Word("Badge taken: ", "Забрали значок: ") + who)
			: (parts[0] == u"t+"_q)
			? (Word("New tester: ", "Новый тестер: ") + who)
			: (parts[0] == u"t-"_q)
			? (Word("Not a tester: ", "Больше не тестер: ") + who)
			: parts[0].startsWith('!')
			? (Word("For everyone: ", "Всем: ")
				+ record.text.trimmed().mid(1).trimmed().left(60))
			: QString();
		if (what.isEmpty()) {
			continue;
		}
		const auto by = NameOf(session, Meta(record.text, '^').toULongLong());
		box->addRow(
			object_ptr<Ui::FlatLabel>(
				box,
				what
					+ '\n'
					+ QDateTime::fromSecsSinceEpoch(record.date).toString(
						u"dd.MM.yyyy HH:mm"_q)
					+ (by.isEmpty() ? QString() : (u", "_q + by)),
				st::boxLabel),
			st::boxRowPadding + style::margins(0, 0, 0, Px(12)));
		++shown;
	}
	if (!shown) {
		box->addRow(object_ptr<Ui::FlatLabel>(
			box,
			Word("Nothing yet", "Пока пусто"),
			st::boxLabel));
	}
	box->addButton(tr::lng_close(), [=] { box->closeBox(); });
}

void DownloadsBox(not_null<Ui::GenericBox*> box) {
	using Ui::Sand::Word;
	box->setTitle(rpl::single(Word("Downloads", "Скачивания")));
	const auto label = box->addRow(object_ptr<Ui::FlatLabel>(
		box,
		Word("Loading...", "Загружаю…"),
		st::boxLabel));
	const auto weak = QPointer<Ui::FlatLabel>(label);
	SandUpdate::Downloads([=](std::vector<SandUpdate::Release> list) {
		if (!weak) {
			return;
		}
		auto text = QString();
		auto total = 0;
		for (const auto &release : list) {
			text += release.version + u": "_q
				+ QString::number(release.count) + '\n';
			total += release.count;
		}
		weak->setText(list.empty()
			? Word("GitHub does not answer", "GitHub не отвечает")
			: (text + Word("Total: ", "Всего: ") + QString::number(total)));
	});
	box->addButton(tr::lng_close(), [=] { box->closeBox(); });
}

// Rows as on a phone: an icon, a name, a few words and a number.
class PanelRow final : public Ui::AbstractButton {
public:
	PanelRow(
		QWidget *parent,
		const style::icon &icon,
		const QString &title,
		const QString &about,
		const QString &count,
		Fn<void()> callback)
	: AbstractButton(parent)
	, _icon(icon)
	, _title(title)
	, _about(about)
	, _count(count) {
		setAccessibleName(title);
		setClickedCallback(std::move(callback));
		resize(width(), Px(50));
	}

protected:
	int resizeGetHeight(int newWidth) override {
		return Px(50);
	}
	void onStateChanged(State was, StateChangeSource source) override {
		update();
	}
	void paintEvent(QPaintEvent *e) override {
		auto p = QPainter(this);
		p.setRenderHint(QPainter::Antialiasing);
		if (isOver() || isDown()) {
			Ui::Sand::PaintPanel(p, rect(), Ui::Sand::Panel(), Px(16));
		}
		_icon.paintInCenter(
			p,
			QRect(Px(6), 0, Px(34), height()),
			Ui::Sand::Fg());
		p.setPen(Ui::Sand::Fg());
		p.setFont(PanelFont(14, false));
		p.drawText(
			QRect(Px(48), Px(6), width() - Px(110), Px(21)),
			Qt::AlignLeft | Qt::AlignVCenter,
			_title);
		p.setPen(Ui::Sand::Sub());
		p.setFont(PanelFont(12, false));
		p.drawText(
			QRect(Px(48), Px(26), width() - Px(110), Px(18)),
			Qt::AlignLeft | Qt::AlignVCenter,
			_about);
		p.drawText(
			rect().marginsRemoved({ 0, 0, Px(28), 0 }),
			Qt::AlignRight | Qt::AlignVCenter,
			_count);
		auto pen = QPen(Ui::Sand::Sub());
		pen.setWidthF(Px(16) / 10.);
		pen.setCapStyle(Qt::RoundCap);
		pen.setJoinStyle(Qt::RoundJoin);
		p.setPen(pen);
		const auto x = width() - Px(16), y = height() / 2, size = Px(4);
		const auto points = std::array{
			QPointF(x, y - size),
			QPointF(x + size, y),
			QPointF(x, y + size),
		};
		p.drawPolyline(points.data(), int(points.size()));
	}

private:
	const style::icon &_icon;
	const QString _title;
	const QString _about;
	const QString _count;

};

void Panel(
		not_null<Ui::GenericBox*> box,
		not_null<Window::SessionController*> controller) {
	using Ui::Sand::Word;
	const auto session = &controller->session();
	const auto loader = LoaderFor(session);
	const auto channel = loader ? loader->channel : nullptr;
	if (channel && channel->canPostMessages()) {
		// The badges that were waiting for the channel.
		SendPending(controller);
	}
	box->setTitle(rpl::single(Word("Admin panel", "Админ-панель")));
	if (loader && !channel) {
		box->addRow(object_ptr<Ui::FlatLabel>(
			box,
			Word(
				"Only you see the badges now. One press makes a public "
				"channel for them, and everyone with Sandgram sees them.",
				"Сейчас значки видишь только ты. Одно нажатие создаст "
				"публичный канал, и их увидят все, у кого Sandgram."),
			st::boxLabel));
		box->addLeftButton(
			rpl::single(Word("Show to everyone", "Включить для всех")),
			[=] {
				MakeChannel(controller, crl::guard(box, [=] {
					box->closeBox();
				}));
			});
	}
	const auto add = [&](
			const style::icon &icon,
			const QString &title,
			const QString &about,
			int count,
			Fn<void()> callback) {
		box->addRow(
			object_ptr<PanelRow>(
				box,
				icon,
				title,
				about,
				count ? QString::number(count) : QString(),
				std::move(callback)),
			style::margins(Px(12), 0, Px(12), 0));
	};
	const auto needChannel = [=](Fn<void()> callback) {
		return [=] {
			const auto loader = LoaderFor(session);
			if (loader && loader->channel) {
				callback();
			} else {
				controller->showToast(Word(
					"Press \"Show to everyone\" first",
					"Сначала нажми «Включить для всех»"));
			}
		};
	};
	add(
		st::menuIconAdd,
		Word("Give a badge", "Выдать значок"),
		Word("Forever or for a time", "Навсегда или на срок"),
		0,
		[=] { controller->show(Box(GiveBox, controller, uint64(0))); });
	add(
		st::menuIconFave,
		Word("All badges", "Все значки"),
		Word("Search, change, take", "Поиск, изменить, забрать"),
		int(Current().size()),
		[=] { controller->show(Box(AllBox, controller)); });
	add(
		st::menuIconChannel,
		Word("Message for everyone", "Сообщение всем"),
		Word("Everyone with Sandgram", "Всем, у кого Sandgram"),
		0,
		needChannel([=] { controller->show(Box(AnnounceBox, controller)); }));
	add(
		st::menuIconReport,
		Word("Bug reports", "Жалобы на баги"),
		Word("Messages with #sandgrambug", "Сообщения с #sandgrambug"),
		0,
		[=] {
			box->closeBox();
			controller->searchMessages(u"#sandgrambug"_q, Dialogs::Key());
		});
	add(
		st::menuIconDownload,
		Word("Downloads", "Скачивания"),
		Word("Of every version", "По каждой версии"),
		0,
		[=] { controller->show(Box(DownloadsBox)); });
	add(
		st::menuIconAdmin,
		Word("Helpers", "Помощники"),
		Word("Admins of the channel", "Админы канала со значками"),
		0,
		needChannel([=] {
			if (const auto loader = LoaderFor(session)) {
				ParticipantsBoxController::Start(
					controller,
					not_null<PeerData*>(loader->channel),
					ParticipantsRole::Admins);
			}
		}));
	add(
		st::menuIconExperimental,
		Word("Testers", "Тестеры"),
		Word("Get a version earlier", "Получают версию раньше"),
		int(Testers().size()),
		needChannel([=] { controller->show(Box(TestersBox, controller)); }));
	add(
		st::menuIconSchedule,
		Word("Journal", "Журнал"),
		Word("Who, whom and when", "Кто, кому и когда"),
		0,
		[=] { controller->show(Box(JournalBox, controller)); });
	box->addButton(tr::lng_close(), [=] { box->closeBox(); });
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
	}
}

std::unique_ptr<Ui::Text::CustomEmoji> MakeOwnMark(Fn<void()> update) {
	return std::make_unique<OwnMark>(std::move(update));
}

void Play() {
	const auto now = crl::now();
	if (now - Played > kPlay) {
		Played = now;
	}
}

DocumentId Mark(not_null<const PeerData*> peer) {
	const auto user = peer->asUser();
	if (!user) {
		return 0;
	} else if (Author(user)) {
		return kOwnMark;
	}
	const auto &list = Current();
	const auto i = list.find(peerToUser(peer->id).bare);
	return (i != end(list) && !Ended(i->second)) ? i->second.mark : 0;
}

QString Title(not_null<const PeerData*> peer) {
	const auto user = peer->asUser();
	if (user && Author(user)) {
		return Ui::Sand::Word("Sandgram developer", "Разработчик Sandgram");
	}
	const auto &list = Current();
	const auto i = peer->isUser()
		? list.find(peerToUser(peer->id).bare)
		: end(list);
	return (i != end(list) && !Ended(i->second))
		? i->second.title
		: QString();
}

bool Admin(not_null<Main::Session*> session) {
	const auto user = session->user();
	const auto id = peerToUser(user->id).bare;
	const auto loader = LoaderFor(session);
	return ranges::contains(kPanelUsers, uint64(id))
		|| !user->username().compare(
			QString::fromLatin1(kOwner),
			Qt::CaseInsensitive)
		|| (loader && loader->channel && loader->channel->canPostMessages());
}

void ShowPanel(not_null<Window::SessionController*> controller) {
	controller->show(Box(Panel, controller));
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
