/*
Sandgram: useful things that Telegram does not have. By woyd (@alacud).
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#include "ui/effects/sand_tools.h"

#include "ui/effects/sand_liquid.h"

#include "base/unixtime.h"
#include "core/application.h"
#include "data/data_chat_filters.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "data/data_thread.h"
#include "data/data_user.h"
#include "dialogs/dialogs_indexed_list.h"
#include "dialogs/dialogs_main_list.h"
#include "dialogs/dialogs_row.h"
#include "history/history.h"
#include "history/history_item.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "ui/effects/sand.h"
#include "ui/layers/generic_box.h"
#include "ui/painter.h"
#include "ui/userpic_view.h"
#include "ui/widgets/checkbox.h"
#include "ui/widgets/fields/input_field.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/vertical_layout.h"
#include "window/main_window.h"
#include "window/window_controller.h"
#include "window/window_session_controller.h"
#include "styles/style_boxes.h"
#include "styles/style_layers.h"
#include "styles/style_widgets.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QFileInfo>
#include <QtCore/QPointer>
#include <QtCore/QSettings>
#include <QtCore/QTimer>
#include <QtGui/QKeyEvent>
#include <QtGui/QPainter>

namespace SandTools {
namespace {

using Ui::Sand::Word;

constexpr auto kHold = 5 * crl::time(1000);

// Pairs of letters that are usual inside of words.
constexpr auto kRussian =
	"авадажазайакал"
	"аманаоапарасат"
	"ахбабебобрбсбу"
	"бщбывавевивнво"
	"врвсвтвыгагдге"
	"гиглгогрдадбдв"
	"дедндодпдрдудя"
	"ебевегедееезей"
	"екелеменеперес"
	"етжажежизаздзн"
	"ивигиеизииийик"
	"илиминиоипирис"
	"итихичишияйбка"
	"киклкнкокрктку"
	"лалелилклолулы"
	"люлямамемимнмо"
	"мумынаненинмнн"
	"ноныняобовогод"
	"оеожозоиойокол"
	"омонооопоросот"
	"очошпапепиплпо"
	"прпупярарериро"
	"рпртрурысасвсе"
	"сискслсмснсосп"
	"ссстсусятатвте"
	"титктнтотртутч"
	"тытьудуеужузул"
	"унурусутучушую"
	"фифохвхихлхоча"
	"чечичтчушешишк"
	"шошсшущиывыдый"
	"ыкыоыпыхыяьеьк"
	"ьньсьтьяэтюдюж"
	"ютявягядязякял"
	"ямянят";
constexpr auto kEnglish =
	"aaabacadafagaiakalamanaparasatavawaybabebgbiblbobrbubycacech"
	"ckclcncocrctcudadedidndodrdsdudyeaecedeeefegeheielemeneoeper"
	"esetevewexeyfafefiflfofrfugageggghgigogrgsgtguhahehhhihlhoia"
	"icidieifigiiiliminioirisitiuivixkekikkknkslalbldlelflilklllo"
	"lplulwlymambmemimompmumynancndnengninknnnonrntnuobocodoeofog"
	"oiokolomonoooporosotouovowpapepgpiplpoppprpsptpupyqurarcrdre"
	"rirkrlrmrnrorprrrsrtrurysascsesfshsiskslsmsnsospssstsuswtatd"
	"tethtitltntotptrtstttutwtyubudueuguiulumunuoupurusutvavevivs"
	"wawewgwhwiwowuxbxtyeyozezo";
constexpr auto kLatinKeys = "qwertyuiop[]asdfghjkl;'zxcvbnm,./`"
	"QWERTYUIOP{}ASDFGHJKL:\"ZXCVBNM<>?~&";
constexpr auto kCyrillicKeys =
	"йцукенгшщзхъфывапролджэячсмитьбю.ё"
	"ЙЦУКЕНГШЩЗХЪФЫВАПРОЛДЖЭЯЧСМИТЬБЮ,Ё?";

[[nodiscard]] QSettings Stored() {
	return QSettings(u"woyd"_q, u"Sandgram"_q);
}

[[nodiscard]] QString Key(Tool tool) {
	switch (tool) {
	case Tool::Layout: return u"toolLayout"_q;
	case Tool::Undo: return u"toolUndo"_q;
	case Tool::Quiet: return u"toolQuiet"_q;
	case Tool::Folders: return u"toolFolders"_q;
	case Tool::Plain: return u"toolPlain"_q;
	}
	Unexpected("Tool in SandTools::Key.");
}

[[nodiscard]] std::array<bool, 5> &States() {
	static auto Result = [] {
		auto result = std::array<bool, 5>();
		const auto settings = Stored();
		for (auto i = 0; i != int(result.size()); ++i) {
			const auto tool = Tool(i);
			result[i] = settings.value(
				Key(tool),
				(tool == Tool::Layout) || (tool == Tool::Undo)).toBool();
		}
		return result;
	}();
	return Result;
}

[[nodiscard]] bool Cyrillic(QChar ch) {
	const auto code = ch.unicode();
	return (code >= 0x0410 && code <= 0x044F)
		|| (code == 0x0401)
		|| (code == 0x0451);
}

[[nodiscard]] bool Latin(QChar ch) {
	const auto code = ch.unicode();
	return (code >= 'a' && code <= 'z') || (code >= 'A' && code <= 'Z');
}

[[nodiscard]] base::flat_set<uint32> Pairs(const char *list) {
	auto result = base::flat_set<uint32>();
	const auto text = QString::fromUtf8(list);
	for (auto i = 0; i + 1 < text.size(); i += 2) {
		result.emplace((uint32(text[i].unicode()) << 16)
			| text[i + 1].unicode());
	}
	return result;
}

struct Score {
	float64 value = 0.;
	int count = 0;
};

[[nodiscard]] Score Count(const QString &text, bool cyrillic) {
	static const auto Russian = Pairs(kRussian);
	static const auto English = Pairs(kEnglish);
	const auto &pairs = cyrillic ? Russian : English;
	const auto lower = text.toLower();
	auto good = 0;
	auto all = 0;
	const auto letter = [](QChar ch) {
		return Latin(ch) || Cyrillic(ch);
	};
	for (auto i = 0; i + 1 < lower.size(); ++i) {
		if (letter(lower[i]) && letter(lower[i + 1])) {
			++all;
			if (pairs.contains((uint32(lower[i].unicode()) << 16)
				| lower[i + 1].unicode())) {
				++good;
			}
		}
	}
	return { all ? (good / float64(all)) : 0., all };
}

struct Quiet {
	int from = 23 * 60;
	int till = 8 * 60;
	QStringList folders; // Empty means all chats.
};

[[nodiscard]] Quiet &QuietState() {
	static auto Result = [] {
		const auto settings = Stored();
		auto result = Quiet();
		result.from = std::clamp(
			settings.value(u"quietFrom"_q, result.from).toInt(),
			0,
			24 * 60 - 1);
		result.till = std::clamp(
			settings.value(u"quietTill"_q, result.till).toInt(),
			0,
			24 * 60 - 1);
		result.folders = settings.value(u"quietFolders"_q).toStringList();
		return result;
	}();
	return Result;
}

[[nodiscard]] QString TimeText(int minutes) {
	return u"%1:%2"_q
		.arg(minutes / 60)
		.arg(minutes % 60, 2, 10, QChar('0'));
}

// Minutes from midnight, -1 for a wrong text.
[[nodiscard]] int ParseTime(const QString &text) {
	auto clean = text.trimmed();
	clean.replace('.', ':');
	const auto parts = clean.split(':');
	auto good = false;
	const auto hours = parts[0].toInt(&good);
	if (!good || hours < 0 || hours > 23 || parts.size() > 2) {
		return -1;
	} else if (parts.size() == 1) {
		return hours * 60;
	}
	const auto minutes = parts[1].toInt(&good);
	return (good && minutes >= 0 && minutes < 60)
		? (hours * 60 + minutes)
		: -1;
}

bool HiddenState = false;

// Black window with gray lines in place of the chats.
class Cover final : public QWidget {
public:
	explicit Cover(QWidget *parent);

	void leave();

protected:
	void paintEvent(QPaintEvent *e) override;
	bool eventFilter(QObject *object, QEvent *e) override;

private:
	const QPointer<QWidget> _parent;
	Ui::Animations::Simple _leaving;

};

[[nodiscard]] std::vector<QPointer<Cover>> &Covers() {
	static auto Result = std::vector<QPointer<Cover>>();
	return Result;
}

Cover::Cover(QWidget *parent)
: QWidget(parent)
, _parent(parent) {
	parent->installEventFilter(this);
	setGeometry(parent->rect());
	setCursor(style::cur_default);
	setFocusPolicy(Qt::NoFocus);
	show();
	raise();
}

void Cover::leave() {
	setAttribute(Qt::WA_TransparentForMouseEvents);
	_leaving.start([=] {
		if (_leaving.animating()) {
			update();
		} else {
			hide();
			deleteLater();
		}
	}, 0., 1., 260, anim::easeOutCubic);
}

bool Cover::eventFilter(QObject *object, QEvent *e) {
	if (object == _parent) {
		if (e->type() == QEvent::Resize) {
			setGeometry(_parent->rect());
		} else if (e->type() == QEvent::ChildAdded) {
			// New layers stay below.
			QTimer::singleShot(0, this, [=] { raise(); });
		}
	}
	return QWidget::eventFilter(object, e);
}

void Cover::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	auto hq = PainterHighQualityEnabler(p);
	p.setOpacity(1. - _leaving.value(0.));
	p.fillRect(rect(), Ui::Sand::Bg());
	Liquid::Clear(p, rect());
	const auto px = [](int value) { return style::ConvertScale(value); };
	const auto line = Ui::Sand::Panel();
	const auto dim = anim::color(Ui::Sand::Bg(), line, 0.6);
	const auto bar = [&](int x, int y, int w, const QColor &color) {
		p.setPen(Qt::NoPen);
		p.setBrush(color);
		p.drawRoundedRect(QRect(x, y, w, px(10)), px(5), px(5));
	};
	const auto wide = (width() > px(560));
	const auto list = wide ? px(330) : width();
	const auto left = wide ? px(90) : px(20);
	auto index = 0;
	for (auto y = px(78); y + px(50) < height() - px(70); y += px(64)) {
		p.setPen(Qt::NoPen);
		p.setBrush(line);
		p.drawEllipse(left, y, px(44), px(44));
		const auto x = left + px(56);
		bar(x, y + px(8), px(60 + (index * 37) % 50), line);
		bar(x, y + px(27), px(90 + (index * 53) % 80), dim);
		++index;
	}
	if (wide) {
		auto y = height() - px(110);
		for (auto i = 0; i != 5 && y > px(140); ++i, y -= px(54)) {
			const auto w = px(130 + (i * 71) % 160);
			const auto mine = (i % 2 == 0);
			p.setBrush(mine ? line : dim);
			p.drawRoundedRect(
				QRect(mine ? (width() - px(20) - w) : (list + px(20)), y, w, px(38)),
				px(17),
				px(17));
		}
	}
	const auto text = Word(
		"Hidden. Ctrl + Shift + H to come back",
		"Скрыто. Ctrl + Shift + H, чтобы вернуть");
	const auto &font = st::semiboldFont;
	const auto w = font->width(text) + px(32), h = px(36);
	const auto pill = QRect(
		(width() - w) / 2,
		height() - h - px(20),
		w,
		h);
	Ui::Sand::PaintPill(p, pill);
	p.setFont(font);
	p.setPen(Ui::Sand::Fg());
	p.drawText(pill, Qt::AlignCenter, text);
}

class Keys final : public QObject {
public:
	using QObject::QObject;

	bool eventFilter(QObject *object, QEvent *e) override {
		const auto type = e->type();
		if (type != QEvent::KeyPress
			&& type != QEvent::KeyRelease
			&& type != QEvent::ShortcutOverride) {
			return false;
		} else if (type == QEvent::KeyPress && object->isWindowType()) {
			const auto key = static_cast<QKeyEvent*>(e);
			constexpr auto kNeeded = Qt::ControlModifier | Qt::ShiftModifier;
			const auto modifiers = key->modifiers() & (kNeeded
				| Qt::AltModifier
				| Qt::MetaModifier);
			// The same key in the Russian layout has another code.
			const auto letter = (key->key() == Qt::Key_H)
				|| (key->key() == 0x0420)
				|| (key->key() == 0x0440)
#ifdef Q_OS_WIN
				|| (key->nativeVirtualKey() == 'H')
#endif
				;
			if (modifiers == kNeeded && letter) {
				if (!key->isAutoRepeat()) {
					ToggleHidden();
				}
				return true;
			}
		}
		// Nobody types into a hidden chat.
		return HiddenState;
	}

};

[[nodiscard]] QString WaitText(TimeId date) {
	const auto passed = std::max(base::unixtime::now() - date, 0);
	const auto minutes = passed / 60, hours = minutes / 60;
	const auto days = hours / 24;
	return (days > 0)
		? Word("waiting %1 d", "ждёт %1 дн.").arg(days)
		: (hours > 0)
		? Word("waiting %1 h", "ждёт %1 ч").arg(hours)
		: Word("waiting %1 min", "ждёт %1 мин").arg(std::max(minutes, 1));
}

class WaitingRow final : public Ui::AbstractButton {
public:
	WaitingRow(
		QWidget *parent,
		not_null<PeerData*> peer,
		const QString &text,
		TimeId date)
	: AbstractButton(parent)
	, _peer(peer)
	, _text(text)
	, _wait(WaitText(date)) {
		resize(width(), style::ConvertScale(58));
	}

protected:
	int resizeGetHeight(int newWidth) override {
		return style::ConvertScale(58);
	}

	void onStateChanged(State was, StateChangeSource source) override {
		update();
	}

	void paintEvent(QPaintEvent *e) override {
		auto p = QPainter(this);
		const auto px = [](int value) { return style::ConvertScale(value); };
		if (isOver() || isDown()) {
			Ui::Sand::PaintPanel(
				p,
				rect().marginsRemoved({ px(8), px(2), px(8), px(2) }),
				Ui::Sand::Hover(),
				px(16));
		}
		const auto size = px(42);
		const auto left = px(18), top = (height() - size) / 2;
		_peer->paintUserpicLeft(p, _view, left, top, width(), size);
		const auto x = left + size + px(12);
		const auto right = width() - px(22);
		const auto &font = st::normalFont;
		const auto wait = font->width(_wait);
		p.setFont(font);
		p.setPen(Ui::Sand::Sub());
		p.drawText(right - wait, px(12) + font->ascent, _wait);
		p.drawText(
			x,
			px(31) + font->ascent,
			font->elided(_text, right - x));
		p.setFont(st::semiboldFont);
		p.setPen(Ui::Sand::Fg());
		p.drawText(
			x,
			px(12) + st::semiboldFont->ascent,
			st::semiboldFont->elided(
				_peer->name(),
				right - wait - px(10) - x));
	}

private:
	const not_null<PeerData*> _peer;
	const QString _text;
	const QString _wait;
	Ui::PeerUserpicView _view;

};

struct WaitingEntry {
	not_null<History*> history;
	QString text;
	TimeId date = 0;
};

[[nodiscard]] std::vector<WaitingEntry> WaitingList(
		not_null<Main::Session*> session) {
	constexpr auto kLimit = 100;
	auto list = std::vector<WaitingEntry>();
	for (const auto &row : session->data().chatsList()->indexed()->all()) {
		const auto history = row->history();
		const auto user = history ? history->peer->asUser() : nullptr;
		const auto item = user ? history->lastMessage() : nullptr;
		if (!item
			|| user->isSelf()
			|| user->isBot()
			|| user->isServiceUser()
			|| user->isRepliesChat()
			|| item->out()
			|| item->isService()) {
			continue;
		}
		list.push_back({
			.history = history,
			.text = item->notificationText().text.simplified().left(120),
			.date = item->date(),
		});
	}
	// The one who waits the longest goes first.
	ranges::sort(list, ranges::less(), &WaitingEntry::date);
	if (int(list.size()) > kLimit) {
		list.erase(begin(list), end(list) - kLimit);
	}
	return list;
}

void Waiting(
		not_null<Ui::GenericBox*> box,
		not_null<Window::SessionController*> controller) {
	const auto list = WaitingList(&controller->session());
	box->setTitle(rpl::single(Word("Waiting for an answer", "Ждут ответа")));
	if (list.empty()) {
		box->addRow(object_ptr<Ui::FlatLabel>(
			box,
			Word("You have answered everyone.", "Ты ответил всем."),
			st::boxLabel));
	}
	for (const auto &entry : list) {
		const auto peer = entry.history->peer;
		const auto row = box->addRow(
			object_ptr<WaitingRow>(box, peer, entry.text, entry.date),
			style::margins());
		row->setClickedCallback([=] {
			const auto id = peer->id;
			box->closeBox();
			controller->showPeerHistory(
				id,
				Window::SectionShow::Way::ClearStack);
		});
	}
	box->addButton(tr::lng_close(), [=] { box->closeBox(); });
}

void QuietBox(
		not_null<Ui::GenericBox*> box,
		not_null<Window::SessionController*> controller,
		Fn<void()> done) {
	box->setTitle(rpl::single(Word("Quiet hours", "Тихие часы")));
	const auto &state = QuietState();
	const auto field = [&](const QString &name, int value) {
		const auto result = box->addRow(object_ptr<Ui::InputField>(
			box,
			st::defaultInputField,
			rpl::single(name),
			TimeText(value)));
		result->setMaxLength(5);
		return result;
	};
	const auto from = field(
		Word("From", "С какого времени"),
		state.from);
	const auto till = field(
		Word("Until", "До какого времени"),
		state.till);
	box->addRow(
		object_ptr<Ui::FlatLabel>(
			box,
			Word(
				"Folders. Nothing is chosen: all chats are quiet.",
				"Папки. Ничего не выбрано: тихо во всех чатах."),
			st::boxLabel),
		st::boxRowPadding + style::margins(0, style::ConvertScale(18), 0, 0));
	auto checks = std::vector<std::pair<QString, Ui::Checkbox*>>();
	const auto owner = &controller->session().data();
	for (const auto &filter : owner->chatsFilters().list()) {
		if (!filter.id()) {
			continue;
		}
		const auto id = QString::number(filter.id());
		checks.emplace_back(id, box->addRow(
			object_ptr<Ui::Checkbox>(
				box,
				filter.titleText().text,
				state.folders.contains(id),
				st::defaultBoxCheckbox),
			st::boxRowPadding + style::margins(0, style::ConvertScale(12), 0, 0)));
	}
	box->addButton(tr::lng_settings_save(), [=] {
		const auto one = ParseTime(from->getLastText());
		const auto two = ParseTime(till->getLastText());
		if (one < 0) {
			from->showError();
			return;
		} else if (two < 0) {
			till->showError();
			return;
		}
		auto &state = QuietState();
		state.from = one;
		state.till = two;
		state.folders.clear();
		for (const auto &[id, check] : checks) {
			if (check->checked()) {
				state.folders.push_back(id);
			}
		}
		auto settings = Stored();
		settings.setValue(u"quietFrom"_q, state.from);
		settings.setValue(u"quietTill"_q, state.till);
		settings.setValue(u"quietFolders"_q, state.folders);
		done();
		box->closeBox();
	});
	box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
	box->setFocusCallback([=] { from->setFocusFast(); });
}

} // namespace

bool On(Tool tool) {
	return States()[int(tool)];
}

void SetOn(Tool tool, bool enabled) {
	auto &state = States()[int(tool)];
	if (state != enabled) {
		state = enabled;
		Stored().setValue(Key(tool), enabled);
	}
}

void Start() {
	static auto Started = false;
	if (!Started) {
		Started = true;
		const auto application = QCoreApplication::instance();
		application->installEventFilter(new Keys(application));
	}
}

bool Hidden() {
	return HiddenState;
}

void ToggleHidden() {
	HiddenState = !HiddenState;
	if (!HiddenState) {
		for (const auto &cover : base::take(Covers())) {
			if (cover) {
				cover->leave();
			}
		}
	}
	Core::App().enumerateWindows([&](not_null<Window::Controller*> window) {
		const auto widget = window->widget();
		const auto body = widget->bodyWidget();
		if (HiddenState) {
			auto picture = body->grab().toImage();
			Covers().push_back(new Cover(body));
			Ui::Sand::Blow(body, std::move(picture), body->rect());
		}
		widget->updateTitle();
	});
}

QString OtherLayout(const QString &text) {
	constexpr auto kMaxLength = 2000;
	if (text.size() < 3
		|| text.size() > kMaxLength
		|| text.startsWith('/')
		|| text.startsWith('@')
		|| text.startsWith('#')
		|| text.contains(u"://"_q)
		|| text.contains(u"www."_q)) {
		return QString();
	}
	const auto latin = ranges::any_of(text, Latin);
	const auto cyrillic = ranges::any_of(text, Cyrillic);
	if (latin == cyrillic) {
		return QString();
	}
	static const auto LatinKeys = QString::fromUtf8(kLatinKeys);
	static const auto CyrillicKeys = QString::fromUtf8(kCyrillicKeys);
	const auto &from = cyrillic ? CyrillicKeys : LatinKeys;
	const auto &to = cyrillic ? LatinKeys : CyrillicKeys;
	auto result = text;
	for (auto &ch : result) {
		const auto index = from.lastIndexOf(ch);
		if (index >= 0) {
			ch = to[index];
		}
	}
	const auto was = Count(text, cyrillic);
	const auto now = Count(result, !cyrillic);
	return (now.count >= 3
		&& now.value >= 0.62
		&& now.value - was.value >= 0.42)
		? result
		: QString();
}

bool QuietNow(not_null<Data::Thread*> thread) {
	if (!On(Tool::Quiet)) {
		return false;
	}
	const auto &state = QuietState();
	const auto time = QTime::currentTime();
	const auto now = time.hour() * 60 + time.minute();
	const auto inside = (state.from <= state.till)
		? (now >= state.from && now < state.till)
		: (now >= state.from || now < state.till);
	if (!inside) {
		return false;
	} else if (state.folders.isEmpty()) {
		return true;
	}
	const auto history = thread->owningHistory();
	for (const auto &filter : history->owner().chatsFilters().list()) {
		if (filter.id()
			&& state.folders.contains(QString::number(filter.id()))
			&& filter.contains(history)) {
			return true;
		}
	}
	return false;
}

QString QuietText() {
	const auto &state = QuietState();
	return TimeText(state.from) + QString::fromUtf8(" – ") + TimeText(state.till);
}

void ShowQuiet(
		not_null<Window::SessionController*> controller,
		Fn<void()> done) {
	controller->show(Box(QuietBox, controller, done));
}

QString Folder(const QString &name, const QString &prefix) {
	if (!On(Tool::Folders)) {
		return QString();
	}
	const auto suffix = QFileInfo(name).suffix().toLower();
	const auto among = [&](const QStringList &list) {
		return list.contains(suffix);
	};
	if (prefix == u"photo"_q
		|| among({ u"jpg"_q, u"jpeg"_q, u"png"_q, u"webp"_q, u"gif"_q, u"heic"_q, u"bmp"_q, u"tiff"_q })) {
		return Word("Photos", "Фото") + '/';
	} else if (prefix == u"video"_q
		|| among({ u"mp4"_q, u"mov"_q, u"mkv"_q, u"webm"_q, u"avi"_q, u"m4v"_q })) {
		return Word("Video", "Видео") + '/';
	} else if (prefix == u"audio"_q
		|| among({ u"mp3"_q, u"ogg"_q, u"oga"_q, u"opus"_q, u"flac"_q, u"wav"_q, u"m4a"_q })) {
		return Word("Audio", "Аудио") + '/';
	}
	return Word("Files", "Файлы") + '/';
}

int WaitingCount(not_null<Main::Session*> session) {
	return int(WaitingList(session).size());
}

void ShowWaiting(not_null<Window::SessionController*> controller) {
	controller->show(Box(Waiting, controller));
}

Pill::Pill(QWidget *parent) : AbstractButton(parent) {
}

void Pill::setText(const QString &text, int maxWidth) {
	const auto side = style::ConvertScale(14);
	const auto &font = st::semiboldFont;
	_text = font->elided(
		QString(text).replace('\n', ' '),
		std::max(maxWidth - 2 * side, side));
	resize(font->width(_text) + 2 * side, style::ConvertScale(30));
	update();
}

void Pill::onStateChanged(State was, StateChangeSource source) {
	update();
}

void Pill::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	Ui::Sand::PaintPanel(
		p,
		rect(),
		(isOver() || isDown()) ? Ui::Sand::Hover() : Ui::Sand::Panel(),
		height() / 2);
	p.setFont(st::semiboldFont);
	p.setPen(Ui::Sand::Fg());
	p.drawText(rect(), Qt::AlignCenter, _text);
}

Held::Held(
	QWidget *parent,
	const QString &text,
	Fn<void()> cancel,
	Fn<void()> send)
: RpWidget(parent)
, _text(QString(text).replace('\n', ' '))
, _cancel(this)
, _send(std::move(send))
, _till(crl::now() + kHold)
, _timer([=] { refresh(); }) {
	_cancel->setClickedCallback(std::move(cancel));
	_timer.callEach(200);
	refresh();
}

void Held::refresh() {
	const auto left = _till - crl::now();
	if (left <= 0) {
		_timer.cancel();
		// The parent removes this widget there.
		crl::on_main(this, [=] { _send(); });
		return;
	}
	const auto right = _cancel->x() + _cancel->width();
	_cancel->setText(
		Word("Undo", "Отменить")
			+ QString::fromUtf8(" · ")
			+ QString::number((left + 999) / 1000),
		style::ConvertScale(200));
	if (right > 0) {
		_cancel->move(right - _cancel->width(), _cancel->y());
	}
}

void Held::place(QRect area) {
	const auto px = [](int value) { return style::ConvertScale(value); };
	const auto side = px(20), skip = px(6);
	const auto &font = st::normalFont;
	const auto wide = std::min(
		font->width(_text) + px(28),
		std::max(area.width() * 2 / 3, px(120)));
	const auto high = px(36);
	const auto full = px(30) + high + _cancel->height() + skip + px(8);
	setGeometry(area.x(), area.y() + area.height() - full, area.width(), full);
	_bubble = QRect(width() - side - wide, px(30), wide, high);
	_cancel->move(
		width() - side - _cancel->width(),
		_bubble.y() + high + skip);
	update();
}

QRect Held::bubble() const {
	return _bubble.translated(pos());
}

void Held::paintBubble(QPainter &p, QRect rect) const {
	Ui::Sand::PaintPanel(
		p,
		rect,
		Ui::Sand::Accent(),
		style::ConvertScale(17));
	const auto side = style::ConvertScale(14);
	const auto inner = rect.marginsRemoved({ side, 0, side, 0 });
	const auto &font = st::normalFont;
	p.setFont(font);
	p.setPen(Ui::Sand::OnAccent());
	p.drawText(
		inner,
		Qt::AlignLeft | Qt::AlignVCenter,
		font->elided(_text, inner.width()));
}

QImage Held::picture() {
	const auto ratio = style::DevicePixelRatio();
	auto result = QImage(
		_bubble.size() * ratio,
		QImage::Format_ARGB32_Premultiplied);
	result.setDevicePixelRatio(ratio);
	result.fill(Qt::transparent);
	auto p = QPainter(&result);
	paintBubble(p, QRect(QPoint(), _bubble.size()));
	p.end();
	return result;
}

void Held::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	auto gradient = QLinearGradient(0, 0, 0, _bubble.y());
	auto color = Ui::Sand::Bg();
	auto clear = color;
	clear.setAlpha(0);
	gradient.setColorAt(0., clear);
	gradient.setColorAt(1., color);
	p.fillRect(rect(), gradient);
	paintBubble(p, _bubble);
}

} // namespace SandTools
