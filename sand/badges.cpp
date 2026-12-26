/*
Sandgram: own check marks, visible only in Sandgram. By woyd (@alacud).
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#include "ui/effects/sand_badges.h"

#include "api/api_common.h"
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
#include "ui/text/text_custom_emoji.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/fields/input_field.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_session_controller.h"
#include "styles/style_boxes.h"
#include "styles/style_layers.h"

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
	"gridz4218-commits/sandgram-desktop/main/badges.json";
constexpr auto kPanelUsers = std::array{ uint64(1441147724) };
constexpr auto kOwner = "alacud";
constexpr auto kRefresh = 15 * 60 * 1000;
constexpr auto kPage = 100;
constexpr auto kPages = 20;
constexpr auto kTitleLimit = 40;

struct Entry {
	DocumentId mark = 0;
	QString title;

	friend inline bool operator==(const Entry&, const Entry&) = default;
};
using List = base::flat_map<uint64, Entry>;

struct Loader {
	base::weak_ptr<Main::Session> session;
	QString username;
	ChannelData *channel = nullptr;
	std::vector<QString> texts; // From new to old.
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
void Apply(List &list, const QString &text) {
	const auto parts = text.trimmed().split(' ', Qt::SkipEmptyParts);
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
			.arg(entry.title));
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

void RequestPage(not_null<Main::Session*> session, int offset, int page) {
	const auto loader = LoaderFor(session);
	if (!loader || !loader->channel) {
		return;
	}
	const auto finish = [=] {
		if (const auto loader = LoaderFor(session)) {
			auto list = List();
			const auto &texts = loader->texts;
			for (auto i = texts.rbegin(); i != texts.rend(); ++i) {
				Apply(list, *i);
			}
			loader->texts.clear();
			Replace(std::move(list));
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
					loader->texts.push_back(qs(data.vmessage()));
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
		loader->texts.clear();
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
		if (!loader || !channel || !channel->isBroadcast()) {
			return;
		}
		loader->channel = channel;
		loader->texts.clear();
		RequestPage(session, 0, 0);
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
		if (const auto strong = weak.get()) {
			Resolve(strong, root.value(u"channel"_q).toString());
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
		controller->showToast(u"Канал с галочками ещё не подключён."_q);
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
}

void Panel(
		not_null<Ui::GenericBox*> box,
		not_null<Window::SessionController*> controller) {
	const auto session = &controller->session();
	box->setTitle(rpl::single(u"Админ-панель"_q));
	box->addRow(object_ptr<Ui::FlatLabel>(
		box,
		u"Галочки видны только в Sandgram."_q,
		st::boxLabel));
	const auto user = box->addRow(object_ptr<Ui::InputField>(
		box,
		st::defaultInputField,
		rpl::single(u"ID пользователя"_q)));
	const auto title = box->addRow(object_ptr<Ui::InputField>(
		box,
		st::defaultInputField,
		rpl::single(u"Подпись, например «Автор»"_q)));
	const auto pack = box->addRow(object_ptr<Ui::InputField>(
		box,
		st::defaultInputField,
		rpl::single(u"Другой значок: ссылка на пак и Enter"_q)));
	const auto picker = box->addRow(object_ptr<Picker>(box, session));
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
			controller->showToast(u"Такой пак не найден."_q);
		}).send();
	}, pack->lifetime());

	const auto id = [=] {
		const auto value = user->getLastText().trimmed().toULongLong();
		if (!value) {
			user->showError();
		}
		return value;
	};
	box->addButton(rpl::single(u"Выдать"_q), [=] {
		const auto value = id();
		if (!value) {
			return;
		} else if (!picker->chosen()) {
			pack->showError();
			return;
		}
		Post(controller, u"+ %1 %2 %3"_q
			.arg(value)
			.arg(picker->chosen())
			.arg(title->getLastText().simplified().left(kTitleLimit)));
		user->setText(QString());
	});
	box->addButton(rpl::single(u"Снять"_q), [=] {
		if (const auto value = id()) {
			Post(controller, u"- %1"_q.arg(value));
			user->setText(QString());
		}
	});
	box->addButton(tr::lng_close(), [=] { box->closeBox(); });
	box->setFocusCallback([=] { user->setFocusFast(); });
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
	return (i != end(list)) ? i->second.mark : 0;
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
	return (i != end(list)) ? i->second.title : QString();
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

} // namespace SandBadges
