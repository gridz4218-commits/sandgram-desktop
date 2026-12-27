/*
Sandgram: cards, greetings and the results of the year. By woyd (@alacud).
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#include "ui/effects/sand_holiday.h"

#include "api/api_common.h"
#include "apiwrap.h"
#include "base/timer.h"
#include "base/unixtime.h"
#include "boxes/peer_list_box.h"
#include "boxes/peer_list_controllers.h"
#include "data/data_channel.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "data/data_thread.h"
#include "data/data_user.h"
#include "dialogs/dialogs_indexed_list.h"
#include "dialogs/dialogs_main_list.h"
#include "dialogs/dialogs_row.h"
#include "history/history.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "mtproto/sender.h"
#include "storage/localimageloader.h"
#include "ui/abstract_button.h"
#include "ui/effects/sand.h"
#include "ui/effects/sand_newyear.h"
#include "ui/layers/generic_box.h"
#include "ui/painter.h"
#include "ui/rp_widget.h"
#include "ui/widgets/checkbox.h"
#include "ui/widgets/fields/input_field.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_session_controller.h"
#include "mainwindow.h"
#include "styles/style_boxes.h"
#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"
#include "styles/style_widgets.h"

#include <QtCore/QBuffer>
#include <QtCore/QDateTime>
#include <QtGui/QClipboard>
#include <QtGui/QGuiApplication>
#include <QtGui/QPainter>

namespace SandHoliday {
namespace {

using Ui::Sand::Word;
using SandNewYear::Thing;

// Greetings are for own people, not for everybody.
constexpr auto kMaxPeople = 50;

[[nodiscard]] int Px(int value) {
	return style::ConvertScale(value);
}

[[nodiscard]] QFont Font(int size, bool bold) {
	auto result = (bold ? st::semiboldFont : st::normalFont)->f;
	result.setPixelSize(Px(size));
	return result;
}

[[nodiscard]] QDateTime Midnight() {
	return QDateTime(QDate(SandNewYear::Year(), 1, 1), QTime(0, 0));
}

[[nodiscard]] bool Before() {
	return QDate::currentDate().month() == 12;
}

[[nodiscard]] QString Form(int count, const char *one, const char *few, const char *many) {
	const auto tens = count % 100, last = count % 10;
	return QString::fromUtf8((tens > 10 && tens < 20)
		? many
		: (last == 1)
		? one
		: (last > 1 && last < 5)
		? few
		: many);
}

[[nodiscard]] qint64 Remaining() {
	return std::max(qint64(0),
		(QDateTime::currentDateTime().msecsTo(Midnight()) + 999) / 1000);
}

[[nodiscard]] QString TimerText(qint64 seconds, bool compact) {
	const auto days = int(seconds / 86400);
	const auto hours = int(seconds / 3600 % 24);
	const auto time = QTime(hours, int(seconds / 60 % 60), int(seconds % 60));
	const auto day = days
		? QString::number(days) + Word("d", "д") + QLatin1Char(' ')
		: QString();
	if (!compact) {
		return day + time.toString(u"HH:mm:ss"_q);
	} else if (days) {
		return day + QString::number(hours) + Word("h", "ч");
	}
	return time.toString(seconds < 60 ? u"mm:ss"_q : u"HH:mm"_q);
}

class Picture final : public Ui::RpWidget {
public:
	using RpWidget::RpWidget;

	void set(const QImage &image) {
		_image = image;
		update();
	}

protected:
	int resizeGetHeight(int newWidth) override {
		return std::min(newWidth, Px(300));
	}
	void paintEvent(QPaintEvent *e) override {
		if (_image.isNull()) {
			return;
		}
		auto p = QPainter(this);
		auto hq = PainterHighQualityEnabler(p);
		const auto side = height();
		const auto area = QRect((width() - side) / 2, 0, side, side);
		auto path = QPainterPath();
		path.addRoundedRect(area, Px(24), Px(24));
		p.setClipPath(path);
		p.drawImage(area, _image);
	}

private:
	QImage _image;

};

void CardBox(
		not_null<Ui::GenericBox*> box,
		not_null<Window::SessionController*> controller) {
	box->setTitle(rpl::single(Word("Card of sand", "Песочная открытка")));
	const auto picture = box->addRow(object_ptr<Picture>(box));
	const auto name = box->addRow(object_ptr<Ui::InputField>(
		box,
		st::defaultInputField,
		rpl::single(Word("Name", "Имя"))),
		st::boxRowPadding + style::margins(0, Px(10), 0, 0));
	name->setMaxLength(24);
	const auto words = box->addRow(object_ptr<Ui::InputField>(
		box,
		st::defaultInputField,
		rpl::single(Word("Words", "Слова")),
		Word("Happy New Year!", "С Новым годом!")));
	words->setMaxLength(120);
	const auto image = box->lifetime().make_state<QImage>();
	const auto redraw = [=] {
		*image = SandNewYear::Card(
			name->getLastText(),
			words->getLastText());
		picture->set(*image);
	};
	// Not on every letter, the card has thousands of grains.
	const auto timer = box->lifetime().make_state<base::Timer>(redraw);
	rpl::merge(
		name->changes(),
		words->changes()
	) | rpl::on_next([=] {
		timer->callOnce(250);
	}, box->lifetime());
	redraw();

	box->addButton(rpl::single(Word("Send", "Отправить")), [=] {
		redraw();
		auto bytes = QByteArray();
		{
			auto buffer = QBuffer(&bytes);
			image->save(&buffer, "PNG");
		}
		const auto weak = base::make_weak(controller);
		const auto list = std::make_shared<base::weak_qptr<Ui::BoxContent>>();
		auto chosen = [=](not_null<Data::Thread*> thread) {
			const auto history = thread->owningHistory();
			history->session().api().sendFile(
				bytes,
				SendMediaType::Photo,
				Api::SendAction(thread));
			if (const auto strong = weak.get()) {
				strong->showToast(Word("Sent", "Отправлено"));
			}
			if (const auto strong = list->get()) {
				strong->closeBox();
			}
		};
		*list = controller->show(Box<PeerListBox>(
			std::make_unique<ChooseRecipientBoxController>(
				&controller->session(),
				std::move(chosen)),
			[=](not_null<PeerListBox*> inner) {
				inner->addButton(tr::lng_cancel(), [=] {
					inner->closeBox();
				});
			}));
	});
	box->addButton(rpl::single(Word("Copy", "Скопировать")), [=] {
		redraw();
		QGuiApplication::clipboard()->setImage(*image);
		controller->showToast(Word("Copied", "Скопировано"));
	});
	box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
	box->setFocusCallback([=] { name->setFocusFast(); });
}

class People final : public ContactsBoxController {
public:
	explicit People(not_null<Window::SessionController*> controller)
	: ContactsBoxController(&controller->session())
	, _controller(controller) {
	}

	void rowClicked(not_null<PeerListRow*> row) override {
		if (!row->checked()
			&& delegate()->peerListSelectedRowsCount() >= kMaxPeople) {
			_controller->showToast(Word(
				"Not more than 50 people",
				"Не больше 50 человек"));
			return;
		}
		delegate()->peerListSetRowChecked(row, !row->checked());
	}

protected:
	void prepareViewHook() override {
		setSortMode(SortMode::Online);
	}
	std::unique_ptr<PeerListRow> createRow(
			not_null<UserData*> user) override {
		return (user->isSelf() || user->isBot())
			? nullptr
			: ContactsBoxController::createRow(user);
	}

private:
	const not_null<Window::SessionController*> _controller;

};

// One after another, so Telegram does not take it for spam.
void SendAll(
		not_null<Window::SessionController*> controller,
		std::vector<not_null<UserData*>> people,
		const QString &text,
		TimeId scheduled) {
	struct State {
		std::vector<not_null<UserData*>> people;
		base::Timer timer;
		int index = 0;
	};
	const auto session = &controller->session();
	const auto state = session->lifetime().make_state<State>();
	state->people = std::move(people);
	const auto weak = base::make_weak(controller);
	state->timer.setCallback([=] {
		if (state->index >= int(state->people.size())) {
			state->timer.cancel();
			if (const auto strong = weak.get()) {
				strong->showToast(scheduled
					? Word(
						"Ready. They leave at midnight.",
						"Готово. Уйдут ровно в 00:00.")
					: Word("Everybody is greeted", "Все поздравлены"));
			}
			return;
		}
		const auto user = state->people[state->index++];
		const auto name = user->firstName.isEmpty()
			? user->name()
			: user->firstName;
		auto personal = text;
		personal.replace(u"{имя}"_q, name).replace(u"{name}"_q, name);
		auto options = Api::SendOptions();
		options.scheduled = scheduled;
		auto message = Api::MessageToSend(Api::SendAction(
			session->data().history(user),
			options));
		message.action.clearDraft = false;
		message.textWithTags = { personal, {} };
		session->api().sendMessage(std::move(message));
	});
	state->timer.callEach(1200);
}

void WordsBox(
		not_null<Ui::GenericBox*> box,
		not_null<Window::SessionController*> controller,
		std::vector<not_null<UserData*>> people) {
	const auto count = int(people.size());
	const auto later = Before();
	box->setTitle(rpl::single(Word("Greeting", "Поздравление")));
	const auto field = box->addRow(object_ptr<Ui::InputField>(
		box,
		st::newGroupDescription,
		Ui::InputField::Mode::MultiLine,
		rpl::single(Word("Text", "Текст")),
		Word("{name}, happy New Year!", "{имя}, с Новым годом!")));
	field->setMaxLength(1000);
	box->addRow(
		object_ptr<Ui::FlatLabel>(
			box,
			later
				? Word(
					"{name} becomes the name of a person. The messages wait "
					"in Telegram, the computer may be turned off.",
					"Вместо {имя} встанет имя человека. Сообщения ждут в самом "
					"Telegram, компьютер можно выключить.")
				: Word(
					"{name} becomes the name of a person.",
					"Вместо {имя} встанет имя человека."),
			st::boxLabel),
		st::boxRowPadding + style::margins(0, Px(10), 0, 0));
	const auto to = Word("Send to %1", "Отправить: %1").arg(
		QString::number(count)
			+ ' '
			+ Word("people", Form(
				count,
				"человек",
				"человека",
				"человек").toUtf8().constData()));
	box->addButton(
		rpl::single(later ? (to + Word(" at 00:00", " в 00:00")) : to),
		[=] {
			const auto text = field->getLastText().trimmed();
			if (text.isEmpty()) {
				field->showError();
				return;
			}
			auto when = TimeId(0);
			if (later) {
				when = base::unixtime::serialize(Midnight());
				if (when < base::unixtime::now() + 60) {
					when = 0;
				}
			}
			SendAll(controller, people, text, when);
			box->closeBox();
		});
	box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
	box->setFocusCallback([=] { field->setFocusFast(); });
}

void ShowPeople(not_null<Window::SessionController*> controller) {
	controller->show(Box<PeerListBox>(
		std::make_unique<People>(controller),
		[=](not_null<PeerListBox*> box) {
			box->setTitle(rpl::single(Word("Whom to greet", "Кого поздравить")));
			box->addButton(rpl::single(Word("Next", "Дальше")), [=] {
				auto people = std::vector<not_null<UserData*>>();
				for (const auto &peer : box->collectSelectedRows()) {
					if (const auto user = peer->asUser()) {
						people.push_back(user);
					}
				}
				if (people.empty()) {
					controller->showToast(Word(
						"Choose somebody",
						"Выбери хотя бы одного"));
					return;
				}
				box->closeBox();
				controller->show(Box(WordsBox, controller, people));
			});
			box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
		}));
}

// Own messages of the year, asked from Telegram chat by chat.
class Counting final : public base::has_weak_ptr {
public:
	Counting(not_null<Main::Session*> session, int year, Fn<void()> changed)
	: _session(session)
	, _api(&session->mtp())
	, _changed(std::move(changed))
	, _year(year)
	, _hours(24)
	, _months(12)
	, _timer([=] { next(); }) {
		constexpr auto kChats = 40;
		const auto from = base::unixtime::serialize(
			QDateTime(QDate(year, 1, 1), QTime(0, 0)));
		const auto list = session->data().chatsList()->indexed();
		for (const auto &row : list->all()) {
			const auto history = row->history();
			const auto peer = history ? history->peer.get() : nullptr;
			if (!peer
				|| peer->isSelf()
				|| peer->isBroadcast()
				|| (peer->isUser() && peer->asUser()->isBot())
				|| history->chatListTimeId() < from) {
				continue;
			}
			_chats.push_back({ peer });
			if (_chats.size() == kChats) {
				break;
			}
		}
		_total = int(_chats.size());
		_timer.callOnce(10);
	}

	[[nodiscard]] bool ready() const {
		return _ready;
	}
	[[nodiscard]] double progress() const {
		return _ready
			? 1.
			: (_done / double(std::max(_total + kTop * 12, 1)));
	}
	[[nodiscard]] int messages() const {
		return _messages;
	}
	[[nodiscard]] QString best() const {
		return (_chats.empty() || !_chats.front().count)
			? QString()
			: _chats.front().peer->shortName();
	}
	[[nodiscard]] int month() const {
		return Best(_months);
	}
	[[nodiscard]] int hour() const {
		return Best(_hours);
	}
	[[nodiscard]] int year() const {
		return _year;
	}
	[[nodiscard]] int talked() const {
		return int(ranges::count_if(_chats, [](const Chat &chat) {
			return chat.count > 0;
		}));
	}

private:
	static constexpr auto kTop = 3;

	struct Chat {
		not_null<PeerData*> peer;
		int count = 0;
	};

	[[nodiscard]] static int Best(const std::vector<int> &list) {
		const auto i = ranges::max_element(list);
		return (i != end(list) && *i > 0) ? int(i - begin(list)) : -1;
	}

	void next() {
		if (_index < _total) {
			const auto index = _index++;
			ask(_chats[index].peer, 0, 100, [=](int count) {
				_chats[index].count = count;
				_messages += count;
			});
			return;
		} else if (!_sorted) {
			_sorted = true;
			ranges::sort(_chats, ranges::greater(), &Chat::count);
		}
		if (_part < kTop * 12) {
			const auto part = _part++;
			const auto chat = part / 12, month = part % 12 + 1;
			if (chat < int(_chats.size()) && _chats[chat].count > 0) {
				ask(_chats[chat].peer, month, 1, [=](int count) {
					_months[month - 1] += count;
				});
			} else {
				++_done;
				_timer.callOnce(1);
			}
			return;
		}
		_ready = true;
		_changed();
	}

	void ask(
			not_null<PeerData*> peer,
			int month,
			int limit,
			Fn<void(int)> done) {
		const auto first = QDate(_year, month ? month : 1, 1);
		const auto last = month ? first.addMonths(1) : first.addYears(1);
		const auto time = [](QDate date) {
			return MTP_int(base::unixtime::serialize(
				QDateTime(date, QTime(0, 0))));
		};
		const auto finish = [=] {
			++_done;
			_changed();
			_timer.callOnce(350);
		};
		using Flag = MTPmessages_Search::Flag;
		_api.request(MTPmessages_Search(
			MTP_flags(Flag::f_from_id),
			peer->input(),
			MTP_string(),
			MTP_inputPeerSelf(),
			MTPInputPeer(), // saved_peer_id
			MTPVector<MTPReaction>(), // saved_reaction
			MTPint(), // top_msg_id
			MTP_inputMessagesFilterEmpty(),
			time(first),
			time(last),
			MTP_int(0), // offset_id
			MTP_int(0), // add_offset
			MTP_int(limit),
			MTP_int(0), // max_id
			MTP_int(0), // min_id
			MTP_long(0) // hash
		)).done([=](const MTPmessages_Messages &result) {
			auto count = 0;
			const auto look = [&](const QVector<MTPMessage> &list) {
				if (month) {
					return;
				}
				for (const auto &message : list) {
					message.match([&](const MTPDmessage &data) {
						if (data.is_out()) {
							const auto when = base::unixtime::parse(
								data.vdate().v);
							++_hours[when.time().hour()];
						}
					}, [](const auto &) {
					});
				}
			};
			result.match([&](const MTPDmessages_messages &data) {
				count = int(data.vmessages().v.size());
				look(data.vmessages().v);
			}, [&](const MTPDmessages_messagesNotModified &data) {
				count = data.vcount().v;
			}, [&](const auto &data) {
				count = data.vcount().v;
				look(data.vmessages().v);
			});
			done(count);
			finish();
		}).fail([=] {
			finish();
		}).send();
	}

	const not_null<Main::Session*> _session;
	MTP::Sender _api;
	const Fn<void()> _changed;
	const int _year = 0;
	std::vector<Chat> _chats;
	std::vector<int> _hours;
	std::vector<int> _months;
	base::Timer _timer;
	int _total = 0;
	int _index = 0;
	int _part = 0;
	int _done = 0;
	int _messages = 0;
	bool _sorted = false;
	bool _ready = false;

};

[[nodiscard]] QString MonthName(int month) {
	if (month < 0) {
		return u"—"_q;
	}
	static const auto Names = std::array{
		std::pair("January", "январь"),
		std::pair("February", "февраль"),
		std::pair("March", "март"),
		std::pair("April", "апрель"),
		std::pair("May", "май"),
		std::pair("June", "июнь"),
		std::pair("July", "июль"),
		std::pair("August", "август"),
		std::pair("September", "сентябрь"),
		std::pair("October", "октябрь"),
		std::pair("November", "ноябрь"),
		std::pair("December", "декабрь"),
	};
	return Word(Names[month].first, Names[month].second);
}

class Results final : public Ui::RpWidget {
public:
	Results(QWidget *parent, not_null<Main::Session*> session)
	: RpWidget(parent)
	, _counting(
		session,
		SandNewYear::Year() - 1,
		crl::guard(this, [=] { update(); })) {
		_timer.setCallback([=] {
			_angle += _counting.ready() ? 0.004 : 0.012;
			update(QRect(0, 0, width(), Px(210)));
		});
		_timer.callEach(Ui::Sand::Weak() ? 66 : 33);
	}

protected:
	int resizeGetHeight(int newWidth) override {
		return Px(318);
	}
	void paintEvent(QPaintEvent *e) override {
		auto p = QPainter(this);
		p.setRenderHint(QPainter::Antialiasing);
		auto sand = Ui::Sand::Fg();
		p.setOpacity(0.5);
		Ui::Sand::PaintSpin(
			p,
			QRect(0, 0, width(), Px(210)),
			4,
			_angle,
			sand);
		p.setOpacity(1.);
		const auto ready = _counting.ready();
		const auto count = _counting.messages();
		p.setPen(Ui::Sand::Fg());
		p.setFont(Font(44, true));
		p.drawText(
			QRect(0, Px(64), width(), Px(56)),
			Qt::AlignCenter,
			QLocale(QLocale::Russian).toString(count));
		p.setPen(Ui::Sand::Sub());
		p.setFont(Font(13, false));
		p.drawText(
			QRect(0, Px(118), width(), Px(22)),
			Qt::AlignCenter,
			ready
				? Word("own messages in %1", "твоих сообщений за %1").arg(
					_counting.year())
				: Word("counting, %1%", "считаю, %1%").arg(
					int(_counting.progress() * 100)));
		const auto gap = Px(8);
		const auto wide = (width() - gap) / 2;
		const auto tile = [&](int index, const QString &about, QString value) {
			const auto area = QRect(
				(index % 2) * (wide + gap),
				Px(212) + (index / 2) * Px(54),
				wide,
				Px(48));
			Ui::Sand::PaintPanel(p, area, Ui::Sand::Panel(), Px(16));
			p.setPen(Ui::Sand::Sub());
			p.setFont(Font(11, false));
			p.drawText(
				area.adjusted(0, Px(5), 0, -Px(25)),
				Qt::AlignCenter,
				about);
			p.setPen(Ui::Sand::Fg());
			p.setFont(Font(14, true));
			p.drawText(
				area.adjusted(Px(6), Px(20), -Px(6), -Px(5)),
				Qt::AlignCenter,
				p.fontMetrics().elidedText(
					(!ready || value.isEmpty()) ? u"—"_q : value,
					Qt::ElideRight,
					wide - Px(12)));
		};
		const auto hour = _counting.hour();
		tile(0, Word("Most of all", "Чаще всего"), _counting.best());
		tile(1, Word("Month", "Месяц"), MonthName(_counting.month()));
		tile(2, Word("Hour", "Час"), (hour < 0)
			? QString()
			: u"%1:00"_q.arg(hour, 2, 10, QChar('0')));
		tile(3, Word("Chats", "Чатов"), QString::number(_counting.talked()));
	}

private:
	Counting _counting;
	base::Timer _timer;
	double _angle = 0.;

};

void ResultsBox(
		not_null<Ui::GenericBox*> box,
		not_null<Window::SessionController*> controller) {
	box->setTitle(rpl::single(Word("The year", "Итоги года")));
	box->addRow(object_ptr<Results>(box, &controller->session()));
	box->addRow(
		object_ptr<Ui::FlatLabel>(
			box,
			Word(
				"The last 40 chats, without channels and bots. "
				"Only you see it.",
				"Последние 40 чатов, без каналов и ботов. Видишь только ты."),
			st::boxLabel),
		st::boxRowPadding + style::margins(0, Px(12), 0, 0));
	box->addButton(tr::lng_close(), [=] { box->closeBox(); });
}

class Row final : public Ui::AbstractButton {
public:
	Row(
		QWidget *parent,
		const style::icon &icon,
		const QString &title,
		const QString &about,
		Fn<void()> callback)
	: AbstractButton(parent)
	, _icon(icon)
	, _title(title)
	, _about(about) {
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
		if (isOver() || isDown()) {
			Ui::Sand::PaintPanel(p, rect(), Ui::Sand::Panel(), Px(16));
		}
		_icon.paintInCenter(
			p,
			QRect(Px(6), 0, Px(34), height()),
			Ui::Sand::Fg());
		const auto text = [&](int top, int tall, const QString &value) {
			const auto wide = width() - Px(60);
			p.drawText(
				QRect(Px(48), top, wide, tall),
				Qt::AlignLeft | Qt::AlignVCenter,
				p.fontMetrics().elidedText(value, Qt::ElideRight, wide));
		};
		p.setPen(Ui::Sand::Fg());
		p.setFont(Font(14, false));
		text(Px(6), Px(21), _title);
		p.setPen(Ui::Sand::Sub());
		p.setFont(Font(12, false));
		text(Px(26), Px(18), _about);
	}

private:
	const style::icon &_icon;
	const QString _title;
	const QString _about;

};

void MenuBox(
		not_null<Ui::GenericBox*> box,
		not_null<Window::SessionController*> controller) {
	box->setTitle(rpl::single(Word("New Year", "Новый год")));
	const auto margins = style::margins(Px(12), 0, Px(12), 0);
	const auto add = [&](
			const style::icon &icon,
			const QString &title,
			const QString &about,
			Fn<void()> callback) {
		box->addRow(
			object_ptr<Row>(box, icon, title, about, std::move(callback)),
			margins);
	};
	add(
		st::menuIconPhoto,
		Word("Card of sand", "Песочная открытка"),
		Word("With a name and own words", "С именем и своими словами"),
		[=] { controller->show(Box(CardBox, controller)); });
	add(
		st::menuIconSchedule,
		Word("Greet own people", "Поздравить своих"),
		Before()
			? Word("Everybody gets it at 00:00", "Каждому уйдёт ровно в 00:00")
			: Word("To everybody by name", "Каждому по имени"),
		[=] { ShowPeople(controller); });
	add(
		st::menuIconStats,
		Word("The year", "Итоги года"),
		Word("Only you see it", "Видишь только ты"),
		[=] { controller->show(Box(ResultsBox, controller)); });
	add(
		st::menuIconPremium,
		Word("Fireworks", "Салют"),
		Word("Countdown and the year of sand", "Отсчёт и год из песка"),
		[=] {
			const auto body = controller->widget()->bodyWidget();
			controller->hideLayer();
			SandNewYear::Show(body, true);
		});
	const auto toggle = [&](Thing thing, const QString &text, int top) {
		const auto check = box->addRow(
			object_ptr<Ui::Checkbox>(
				box,
				text,
				SandNewYear::On(thing),
				st::defaultBoxCheckbox),
			st::boxRowPadding + style::margins(0, top, 0, 0));
		check->checkedChanges() | rpl::on_next([=](bool checked) {
			SandNewYear::SetOn(thing, checked);
			if (checked && thing == Thing::Drifts && !Ui::Sand::Winter()) {
				Ui::Sand::SetWinter(2);
			}
			controller->widget()->update();
		}, check->lifetime());
	};
	toggle(Thing::Garland, Word("Garland", "Гирлянда"), Px(16));
	toggle(
		Thing::Drifts,
		Word("Snow on the messages", "Снег на сообщениях"),
		Px(12));
	toggle(Thing::Hat, Word("Hats on the photos", "Шапки на авах"), Px(12));
	box->addButton(tr::lng_close(), [=] { box->closeBox(); });
}

class ClockFace final : public Ui::RpWidget {
public:
	explicit ClockFace(QWidget *parent) : RpWidget(parent) {
		_timer.setCallback([=] {
			update();
			if (!Remaining()) {
				_timer.cancel();
			}
		});
		_timer.callEach(1000);
	}

protected:
	int resizeGetHeight(int) override {
		return Px(168);
	}
	void paintEvent(QPaintEvent *) override {
		auto p = QPainter(this);
		auto hq = PainterHighQualityEnabler(p);
		const auto side = Px(92);
		Ui::Sand::PaintForm(p, QRect((width() - side) / 2, 0, side, side),
			Ui::Sand::kTreeForm);
		const auto left = Remaining();
		p.setPen(Ui::Sand::Fg());
		p.setFont(Font(left ? 24 : 17, true));
		p.drawText(QRect(0, side, width(), Px(40)), Qt::AlignCenter,
			left ? TimerText(left, false) : Word("Happy New Year!", "С Новым годом!"));
		p.setPen(Ui::Sand::Sub());
		p.setFont(Font(13, false));
		p.drawText(QRect(0, side + Px(40), width(), Px(24)), Qt::AlignCenter,
			Midnight().toString(u"dd.MM.yyyy  HH:mm"_q));
	}

private:
	base::Timer _timer;
};

void CountdownBox(
		not_null<Ui::GenericBox*> box,
		not_null<Window::SessionController*> controller) {
	box->setTitle(rpl::single(Word("Till the New Year", "До Нового года")));
	box->addRow(object_ptr<ClockFace>(box));
	box->addButton(rpl::single(Word("New Year", "Новый год")), [=] {
		ShowMenu(controller);
	});
	box->addButton(tr::lng_close(), [=] { box->closeBox(); });
}

class Countdown final : public Ui::AbstractButton {
public:
	Countdown(
		not_null<QWidget*> parent,
		not_null<Window::SessionController*> controller,
		Fn<void()> changed)
	: AbstractButton(parent)
	, _text(TimerText(Remaining(), true)) {
		resize(Px(44), Px(60));
		setCursor(style::cur_pointer);
		setAccessibleName(Word("Till the New Year", "До Нового года"));
		setClickedCallback([=] { controller->show(Box(CountdownBox, controller)); });
		_timer.setCallback([=] {
			const auto left = Remaining();
			if (!Before() || !left) {
				_timer.cancel();
				hide();
				changed();
				return;
			}
			const auto text = TimerText(left, true);
			if (_text != text) {
				_text = text;
				update();
			}
		});
		_timer.callEach(1000);
	}

protected:
	void onStateChanged(State, StateChangeSource) override {
		update();
	}
	void paintEvent(QPaintEvent *) override {
		auto p = QPainter(this);
		auto hq = PainterHighQualityEnabler(p);
		if (isOver() || isDown()) {
			Ui::Sand::PaintPanel(p, rect().adjusted(0, 1, 0, -1), Ui::Sand::Panel());
		}
		const auto side = std::min(width(), Px(40));
		Ui::Sand::PaintForm(p, QRect((width() - side) / 2, Px(1), side, side),
			Ui::Sand::kTreeForm);
		p.setPen(Ui::Sand::Fg());
		p.setFont(Font(10, true));
		if (p.fontMetrics().horizontalAdvance(_text) > width() - Px(2)) {
			p.setFont(Font(9, true));
		}
		p.drawText(QRect(0, Px(40), width(), Px(16)), Qt::AlignCenter, _text);
	}

private:
	QString _text;
	base::Timer _timer;
};

} // namespace

void ShowMenu(not_null<Window::SessionController*> controller) {
	controller->show(Box(MenuBox, controller));
}

base::unique_qptr<Ui::RpWidget> CreateCountdown(
		not_null<QWidget*> parent,
		not_null<Window::SessionController*> controller,
		Fn<void()> changed) {
	if (!Before() || !SandNewYear::Season()) {
		return nullptr;
	}
	return base::make_unique_q<Countdown>(
		parent,
		controller,
		std::move(changed));
}

} // namespace SandHoliday
