/*
Sandgram: leaving forgotten channels and groups. By woyd (@alacud).
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#include "ui/effects/sand_clean.h"

#include "apiwrap.h"
#include "base/call_delayed.h"
#include "base/unixtime.h"
#include "data/data_channel.h"
#include "data/data_chat.h"
#include "data/data_chat_filters.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "dialogs/dialogs_indexed_list.h"
#include "dialogs/dialogs_main_list.h"
#include "dialogs/dialogs_row.h"
#include "history/history.h"
#include "history/history_item.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "mainwindow.h"
#include "ui/abstract_button.h"
#include "ui/boxes/confirm_box.h"
#include "ui/effects/sand.h"
#include "ui/layers/generic_box.h"
#include "ui/painter.h"
#include "ui/ui_utility.h"
#include "ui/userpic_view.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/slide_wrap.h"
#include "ui/wrap/vertical_layout.h"
#include "window/main_window.h"
#include "window/window_session_controller.h"
#include "styles/style_boxes.h"
#include "styles/style_layers.h"
#include "styles/style_widgets.h"

#include <QtGui/QPainterPath>

namespace SandClean {
namespace {

using Ui::Sand::Word;

constexpr auto kDay = TimeId(24 * 60 * 60);
constexpr auto kMonth = 30 * kDay;
constexpr auto kRequests = 60;
constexpr auto kPause = crl::time(900); // Between two leaves.

[[nodiscard]] int Px(int value) {
	return style::ConvertScale(value);
}

struct Entry {
	not_null<PeerData*> peer;
	int unread = 0;
	MsgId read = 0; // The last message that was read.
	TimeId date = 0; // When it was sent, zero while it is not known.
};

[[nodiscard]] bool Own(not_null<PeerData*> peer) {
	if (const auto channel = peer->asChannel()) {
		return channel->amCreator() || !channel->amIn();
	} else if (const auto chat = peer->asChat()) {
		return chat->amCreator() || !chat->amIn();
	}
	return true;
}

[[nodiscard]] std::vector<Entry> Collect(not_null<Main::Session*> session) {
	auto result = std::vector<Entry>();
	for (const auto &row : session->data().chatsList()->indexed()->all()) {
		const auto history = row->history();
		if (!history
			|| history->peer->isUser()
			|| history->isPinnedDialog(FilterId())
			|| Own(history->peer)) {
			continue;
		}
		const auto last = history->lastMessage();
		if (!last) {
			continue;
		}
		auto entry = Entry{ .peer = history->peer };
		entry.unread = history->unreadCount();
		if (!entry.unread) {
			// Everything is read, so it counts from the last message.
			entry.date = last->date();
		} else {
			entry.read = history->inboxReadTillId();
			if (const auto item = session->data().message(
					history->peer,
					entry.read)) {
				entry.date = item->date();
			}
		}
		result.push_back(entry);
	}
	return result;
}

[[nodiscard]] QString Ago(TimeId date) {
	const auto months = std::max((base::unixtime::now() - date) / kMonth, 1);
	return QString::number(months) + Word(" mo.", " мес.");
}

class Row final : public Ui::AbstractButton {
public:
	Row(QWidget *parent, const Entry &entry)
	: AbstractButton(parent)
	, _peer(entry.peer)
	, _about((entry.peer->isBroadcast()
		? Word("channel, ", "канал, ")
		: Word("group, ", "группа, "))
		+ Ago(entry.date)
		+ (entry.unread
			? (u", "_q
				+ QString::number(entry.unread)
				+ Word(" new", " новых"))
			: Word(", silent", ", молчит"))) {
		setAccessibleName(entry.peer->name());
	}

	[[nodiscard]] bool checked() const {
		return _checked;
	}
	void setChecked(bool checked) {
		_checked = checked;
		update();
	}

protected:
	int resizeGetHeight(int newWidth) override {
		return Px(58);
	}
	void onStateChanged(State was, StateChangeSource source) override {
		update();
	}
	void paintEvent(QPaintEvent *e) override {
		auto p = QPainter(this);
		p.setRenderHint(QPainter::Antialiasing);
		if (isOver() || isDown()) {
			Ui::Sand::PaintPanel(
				p,
				rect().marginsRemoved({ Px(8), Px(2), Px(8), Px(2) }),
				Ui::Sand::Hover(),
				Px(16));
		}
		const auto size = Px(42);
		const auto left = Px(18), top = (height() - size) / 2;
		_peer->paintUserpicLeft(p, _view, left, top, width(), size);
		const auto mark = Px(22);
		const auto circle = QRectF(
			width() - Px(22) - mark,
			(height() - mark) / 2.,
			mark,
			mark);
		if (_checked) {
			p.setPen(Qt::NoPen);
			p.setBrush(Ui::Sand::Accent());
			p.drawEllipse(circle);
			auto pen = QPen(Ui::Sand::OnAccent(), Px(20) / 10.);
			pen.setCapStyle(Qt::RoundCap);
			pen.setJoinStyle(Qt::RoundJoin);
			p.setPen(pen);
			p.setBrush(Qt::NoBrush);
			auto path = QPainterPath();
			path.moveTo(circle.topLeft() + QPointF(mark * 0.29, mark * 0.52));
			path.lineTo(circle.topLeft() + QPointF(mark * 0.44, mark * 0.67));
			path.lineTo(circle.topLeft() + QPointF(mark * 0.72, mark * 0.36));
			p.drawPath(path);
		} else {
			p.setPen(QPen(Ui::Sand::Sub(), Px(16) / 10.));
			p.setBrush(Qt::NoBrush);
			p.drawEllipse(circle.adjusted(1, 1, -1, -1));
		}
		const auto x = left + size + Px(12);
		const auto wide = int(circle.x()) - Px(10) - x;
		p.setFont(st::semiboldFont);
		p.setPen(Ui::Sand::Fg());
		p.drawText(
			x,
			Px(12) + st::semiboldFont->ascent,
			st::semiboldFont->elided(_peer->name(), wide));
		p.setFont(st::normalFont);
		p.setPen(Ui::Sand::Sub());
		p.drawText(
			x,
			Px(31) + st::normalFont->ascent,
			st::normalFont->elided(_about, wide));
	}

private:
	const not_null<PeerData*> _peer;
	const QString _about;
	Ui::PeerUserpicView _view;
	bool _checked = false;

};

// A month, three months or half a year.
class Periods final : public Ui::RpWidget {
public:
	explicit Periods(QWidget *parent) : RpWidget(parent) {
		setCursor(style::cur_pointer);
	}

	[[nodiscard]] rpl::producer<int> value() const {
		return _index.value();
	}
	[[nodiscard]] TimeId seconds() const {
		return kMonth * std::array{ 1, 3, 6 }[_index.current()];
	}

protected:
	int resizeGetHeight(int newWidth) override {
		return Px(40);
	}
	void mousePressEvent(QMouseEvent *e) override {
		_index = std::clamp(e->pos().x() * 3 / std::max(width(), 1), 0, 2);
		update();
	}
	void paintEvent(QPaintEvent *e) override {
		auto p = QPainter(this);
		Ui::Sand::PaintPanel(p, rect(), Ui::Sand::Panel(), Px(13));
		const auto names = std::array{
			Word("A month", "Месяц"),
			Word("3 months", "3 месяца"),
			Word("Half a year", "Полгода"),
		};
		for (auto i = 0; i != 3; ++i) {
			const auto area = QRect(
				width() * i / 3,
				0,
				width() * (i + 1) / 3 - width() * i / 3,
				height()
			).marginsRemoved({ Px(3), Px(3), Px(3), Px(3) });
			const auto active = (_index.current() == i);
			if (active) {
				Ui::Sand::PaintPanel(p, area, Ui::Sand::Accent(), Px(10));
			}
			p.setFont(st::semiboldFont);
			p.setPen(active ? Ui::Sand::OnAccent() : Ui::Sand::Fg());
			p.drawText(area, Qt::AlignCenter, names[i]);
		}
	}

private:
	rpl::variable<int> _index = 1;

};

void CleanBox(
		not_null<Ui::GenericBox*> box,
		not_null<Window::SessionController*> controller) {
	struct Line {
		not_null<PeerData*> peer;
		QPointer<Row> row;
		QPointer<Ui::SlideWrap<Row>> wrap;
	};
	struct State {
		std::vector<Entry> entries;
		std::vector<Line> lines;
		rpl::variable<int> count = 0;
		bool scheduled = false;
	};
	const auto session = &controller->session();
	const auto state = box->lifetime().make_state<State>();
	state->entries = Collect(session);

	box->setTitle(rpl::single(Word("Cleaning", "Уборка")));
	box->setWidth(st::boxWideWidth);
	box->addRow(object_ptr<Ui::FlatLabel>(
		box,
		Word("Not opened for longer than", "Не открывал дольше, чем"),
		st::defaultSubTextLabel));
	const auto periods = box->addRow(
		object_ptr<Periods>(box),
		st::boxRowPadding + style::margins(0, Px(8), 0, Px(8)));
	const auto list = box->addRow(
		object_ptr<Ui::VerticalLayout>(box),
		style::margins());

	const auto recount = [=] {
		state->count = int(ranges::count_if(state->lines, [](const Line &line) {
			return line.row && line.row->checked();
		}));
	};
	const auto rebuild = [=] {
		state->scheduled = false;
		auto was = base::flat_set<not_null<PeerData*>>();
		for (const auto &line : state->lines) {
			if (line.row && line.row->checked()) {
				was.emplace(line.peer);
			}
		}
		state->lines.clear();
		list->clear();
		const auto till = base::unixtime::now() - periods->seconds();
		auto shown = std::vector<Entry>();
		for (const auto &entry : state->entries) {
			if (entry.date && entry.date < till) {
				shown.push_back(entry);
			}
		}
		ranges::sort(shown, ranges::less(), &Entry::date);
		for (const auto &entry : shown) {
			const auto wrap = list->add(object_ptr<Ui::SlideWrap<Row>>(
				list,
				object_ptr<Row>(list, entry)));
			const auto row = wrap->entity();
			row->setChecked(was.contains(entry.peer));
			row->setClickedCallback([=] {
				row->setChecked(!row->checked());
				recount();
			});
			wrap->show(anim::type::instant);
			state->lines.push_back({ entry.peer, row, wrap });
		}
		if (shown.empty()) {
			list->add(
				object_ptr<Ui::FlatLabel>(
					list,
					Word(
						"Nothing is forgotten here.",
						"Чисто, забытых каналов и групп нет."),
					st::boxLabel),
				st::boxRowPadding + style::margins(0, Px(18), 0, Px(18)));
		}
		list->resizeToWidth(box->width());
		recount();
	};
	periods->value() | rpl::on_next(rebuild, list->lifetime());

	// The date of the last read message is asked only for a part of them.
	auto asked = 0;
	for (auto i = 0; i != int(state->entries.size()); ++i) {
		const auto &entry = state->entries[i];
		if (entry.date || !entry.read || asked++ >= kRequests) {
			continue;
		}
		const auto peer = entry.peer;
		const auto id = entry.read;
		session->api().requestMessageData(peer, id, crl::guard(box, [=] {
			if (const auto item = session->data().message(peer, id)) {
				state->entries[i].date = item->date();
				if (!state->scheduled) {
					state->scheduled = true;
					base::call_delayed(200, box, rebuild);
				}
			}
		}));
	}

	box->addRow(
		object_ptr<Ui::FlatLabel>(
			box,
			Word(
				"Private and pinned chats and your own channels are never here.",
				"Личных, закреплённых и твоих собственных чатов здесь нет."),
			st::defaultSubTextLabel),
		st::boxRowPadding + style::margins(0, Px(10), 0, 0));

	const auto leave = [=] {
		auto delay = crl::time();
		const auto body = controller->widget()->bodyWidget();
		for (const auto &line : state->lines) {
			if (!line.row || !line.row->checked()) {
				continue;
			}
			const auto peer = line.peer;
			const auto row = line.row;
			const auto wrap = line.wrap;
			// The server does not like many leaves at once.
			base::call_delayed(delay, session, [=] {
				if (row && wrap && row->isVisible()) {
					Ui::Sand::Blow(
						body,
						Ui::GrabWidgetToImage(row),
						Ui::MapFrom(body, row, row->rect()));
					row->setChecked(false);
					wrap->hide(anim::type::normal);
				}
				session->api().deleteConversation(peer, false);
			});
			delay += kPause;
			state->entries.erase(
				ranges::remove(state->entries, peer, &Entry::peer),
				end(state->entries));
		}
		state->count = 0;
	};
	box->addButton(
		state->count.value() | rpl::map([](int count) {
			return count
				? (Word("Leave: ", "Выйти: ") + QString::number(count))
				: Word("Nothing is chosen", "Ничего не выбрано");
		}),
		[=] {
			const auto count = state->count.current();
			if (!count) {
				return;
			}
			controller->show(Ui::MakeConfirmBox({
				.text = Word(
					"Leave the chosen channels and groups: ",
					"Выйти из выбранных каналов и групп: ")
					+ QString::number(count)
					+ '?',
				.confirmed = crl::guard(box, [=](Fn<void()> close) {
					close();
					leave();
				}),
				.confirmText = rpl::single(Word("Leave", "Выйти")),
			}));
		});
	box->addButton(tr::lng_close(), [=] { box->closeBox(); });
}

} // namespace

void Show(not_null<Window::SessionController*> controller) {
	controller->show(Box(CleanBox, controller));
}

} // namespace SandClean
