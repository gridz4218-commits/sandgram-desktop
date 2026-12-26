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
	for (const auto &document : list) {
		if (int(_ids.size()) == kLimit) {
			break;
		}
		_ids.push_back(document->id);
		_emoji.push_back(_session->data().customEmojiManager().create(
			document,
			[=] { update(); }));
	}
	_chosen = _ids.empty() ? 0 : _ids.front();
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
		rpl::single(u"Ссылка на пак эмодзи и Enter"_q)));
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

DocumentId Mark(not_null<const PeerData*> peer) {
	if (!peer->isUser()) {
		return 0;
	}
	const auto &list = Current();
	const auto i = list.find(peerToUser(peer->id).bare);
	return (i != end(list)) ? i->second.mark : 0;
}

QString Title(not_null<const PeerData*> peer) {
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
