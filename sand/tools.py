"""0.07: useful things, the own badge and sand for deleted messages."""
import os, re, shutil

here = os.path.dirname(os.path.abspath(__file__))


def apply(root, S, edit):
    for name in ('cpp', 'h'):
        shutil.copy(os.path.join(here, 'tools.' + name), S('ui/effects/sand_tools.' + name))
    edit(os.path.join(root, 'CMakeLists.txt'),
        ('    ui/effects/sand_demo.cpp\n', '    ui/effects/sand_demo.cpp\n    ui/effects/sand_tools.cpp\n    ui/effects/sand_tools.h\n'))

    def include(path, own, *more):
        lines = ''.join(f'#include "{name}"\n' for name in ('ui/effects/sand_tools.h',) + more)
        edit(path, (f'#include "{own}"\n', f'#include "{own}"\n\n{lines}'))

    edit(S('core/application.cpp'),
        ('#include "ui/effects/sand.h"\n', '#include "ui/effects/sand.h"\n#include "ui/effects/sand_tools.h"\n'),
        ('	Ui::Sand::Start();\n', '	Ui::Sand::Start();\n	SandTools::Start();\n'))
    deleted(S)
    badge(S, edit, include)
    field(S, edit, include)

    # Quiet hours and the hidden window.
    path = S('window/notifications_manager.cpp')
    include(path, 'window/notifications_manager.h')
    edit(path,
        ('			.silent = (forceSilent\n', '			.silent = (forceSilent\n				|| SandTools::QuietNow(thread)\n'),
        ('	const auto hideEverything = Core::App().passcodeLocked()\n', '	const auto hideEverything = Core::App().passcodeLocked()\n		|| SandTools::Hidden()\n'))
    path = S('window/main_window.cpp')
    include(path, 'window/main_window.h')
    edit(path,
        ('	const auto suffix = nativeTitleSuffix();\n	const auto settings = Core::App().settings().windowTitleContent();\n', '	const auto suffix = nativeTitleSuffix();\n	if (SandTools::Hidden()) {\n		setDialogTitle(u"Sandgram"_q + suffix, nullptr);\n		return;\n	}\n	const auto settings = Core::App().settings().windowTitleContent();\n'))

    # Downloads by their type.
    path = S('data/data_document.cpp')
    include(path, 'data/data_document.h')
    edit(path,
        ('''	if (toDirectory) {
		path = dir.absolutePath() + '/';
	}
	if (path.isEmpty()) return QString();
''', '''	if (toDirectory) {
		path = dir.absolutePath() + '/';
	}
	if (path.isEmpty()) return QString();
	if (!toDirectory
		&& Core::App().settings().downloadPath() != FileDialog::Tmp()) {
		path += SandTools::Folder(name, prefix);
	}
'''))
    path = S('media/view/media_view_overlay_widget.cpp')
    include(path, 'media/view/media_view_overlay_widget.h')
    edit(path,
        ('''		path = Core::App().settings().downloadPath();
	}
	if (path.isEmpty()) return;
	QString toName;
''', '''		path = Core::App().settings().downloadPath();
	}
	if (path.isEmpty()) return;
	if (Core::App().settings().downloadPath() != FileDialog::Tmp()) {
		path += SandTools::Folder(
			_document ? _document->filename() : QString(),
			_document
				? (_document->isVideoFile() ? u"video"_q : u"doc"_q)
				: u"photo"_q);
	}
	QString toName;
'''))

    # Stories and similar channels.
    path = S('dialogs/ui/dialogs_stories_content.cpp')
    include(path, 'dialogs/ui/dialogs_stories_content.h')
    edit(path,
        ('''		not_null<Main::Session*> session,
		Data::StorySourcesList list) {
	return [=](auto consumer) {
''', '''		not_null<Main::Session*> session,
		Data::StorySourcesList list) {
	if (SandTools::On(SandTools::Tool::Plain)) {
		return rpl::single(Content());
	}
	return [=](auto consumer) {
'''))
    path = S('history/history_item_helpers.cpp')
    include(path, 'history/history_item_helpers.h')
    edit(path,
        ('		.flags = MessageFlag::Local | MessageFlag::ShowSimilarChannels,\n', '		.flags = MessageFlag::Local\n			| (SandTools::On(SandTools::Tool::Plain)\n				? MessageFlag()\n				: MessageFlag::ShowSimilarChannels),\n'))

    path = S('window/window_main_menu.cpp')
    include(path, 'window/window_main_menu.h', 'ui/effects/sand.h', 'media/stories/media_stories_post.h')
    edit(path,
        ('''		addAction(
			tr::lng_menu_calls(),
''', '''		addAction(
			rpl::single(Ui::Sand::Word("Waiting for an answer", "Ждут ответа")),
			{ &st::menuIconChatBubble }
		)->setClickedCallback([=] {
			SandTools::ShowWaiting(controller);
		});
		if (Media::Stories::CanPostStory(controller->session().user())) {
			addAction(
				rpl::single(Ui::Sand::Word("New story", "Новая история")),
				{ &st::menuIconStoryPost }
			)->setClickedCallback([=] {
				Media::Stories::PostStory(
					controller,
					controller->session().user());
			});
		}
		addAction(
			tr::lng_menu_calls(),
'''))

    path = S('settings/sections/settings_main.cpp')
    edit(path,
        ('#include "ui/effects/sand.h"\n', '#include "ui/effects/sand.h"\n#include "ui/effects/sand_tools.h"\n'),
        ('	builder.addSubsectionTitle(rpl::single(Ui::Sand::Word("Background shape", "Фигура на фоне")));\n', USEFUL + '	builder.addSubsectionTitle(rpl::single(Ui::Sand::Word("Background shape", "Фигура на фоне")));\n'))


def deleted(S):
    # Own sand in place of the video card effect, it works on any computer.
    path = S('ui/effects/thanos_effect.cpp')
    with open(path, encoding='utf-8', newline='') as f:
        text = f.read().replace('\r\n', '\n')
    def body(start, new):
        nonlocal text
        a = text.index(start)
        b = text.index('\n}\n', a) + 3
        text = text[:a] + start + '\n' + new + '}\n' + text[b:]
    body('bool ThanosEffect::Supported() {', '	return !PowerSaving::On(PowerSaving::kChatEffects)\n		&& !PowerSaving::On(PowerSaving::kAnimations);\n')
    body('void ThanosEffect::WarmUp() {', '')
    body('void ThanosEffect::addItem(QImage snapshot, QRect rect) {', '	Ui::Sand::Blow(_parent, std::move(snapshot), rect);\n')
    text = text.replace('#include "ui/effects/thanos_effect.h"\n', '#include "ui/effects/thanos_effect.h"\n\n#include "ui/effects/sand.h"\n', 1)
    with open(path, 'w', encoding='utf-8', newline='') as f:
        f.write(text)


def badge(S, edit, include):
    edit(S('history/view/history_view_send_action.h'),
        ('	bool paint(\n', '	[[nodiscard]] int sandWidth() const {\n		return _sendActionAnimation\n			? (_sendActionAnimation.width() + _sendActionText.maxWidth())\n			: 0;\n	}\n	bool paint(\n'))


def field(S, edit, include):
    edit(S('history/history_widget.h'),
        ('class HistoryWidget final\n', 'namespace SandTools {\nclass Pill;\nclass Held;\n} // namespace SandTools\n\nclass HistoryWidget final\n'),
        ('\tvoid send(Api::SendOptions options, bool withAiStyle = true);\n', '\tvoid send(Api::SendOptions options, bool withAiStyle = true);\n	[[nodiscard]] bool sandHold(Api::SendOptions options);\n	void sandRelease();\n	void sandTakeBack(bool animated);\n	void sandCheckLayout();\n	void sandShowFix(const QString &text);\n	void sandPlace();\n'),
        ('	object_ptr<Ui::InputField> _field;\n', '	object_ptr<Ui::InputField> _field;\n	base::unique_qptr<SandTools::Pill> _sandFix;\n	base::unique_qptr<SandTools::Held> _sandHeld;\n	TextWithTags _sandHeldText;\n	Api::SendOptions _sandHeldOptions;\n	crl::time _sandHeldAt = 0;\n	bool _sandReleasing = false;\n	QString _sandTyped;\n	int _sandFixed = -1;\n	bool _sandFixRefused = false;\n	bool _sandFixKeys = false;\n'))
    path = S('history/history_widget.cpp')
    include(path, 'history/history_widget.h')
    edit(path, ('#include "history/history_widget.h"\n', '#include "history/history_widget.h"\n\n#include "ui/effects/sand_keyboard.h"\n'))
    edit(path,
        ('	Ui::Sand::Pulse(this);\n', '	if (sandHold(options)) {\n		return;\n	}\n	Ui::Sand::Pulse(this);\n'),
        ('void HistoryWidget::sendRichDraft(\n', HOLD + 'void HistoryWidget::sendRichDraft(\n'),
        ('	_pinnedClickedId = FullMsgId();\n	_minPinnedId = std::nullopt;\n	_showAtMsgParams = {};\n', '	if (_sandHeld && _peer && _peer->id != peerId) {\n		sandRelease();\n	}\n	_pinnedClickedId = FullMsgId();\n	_minPinnedId = std::nullopt;\n	_showAtMsgParams = {};\n'),
        ('	if (_history) {\n		// Saving a draft on account switching.\n', '	if (_history) {\n		if (_sandHeld) {\n			// The message is not lost, it becomes a draft.\n			sandTakeBack(false);\n		}\n		// Saving a draft on account switching.\n'),
        ('	checkCharsCount();\n\n	updateSendButtonType();\n', '	checkCharsCount();\n	sandCheckLayout();\n\n	updateSendButtonType();\n'))


HOLD = r'''bool HistoryWidget::sandHold(Api::SendOptions options) {
	using namespace SandTools;
	if (_sandReleasing || !_history) {
		return false;
	} else if (_sandHeld) {
		// The second message or Enter sends the first one right now.
		const auto empty = _field->getLastText().trimmed().isEmpty();
		if (empty && crl::now() - _sandHeldAt < 600) {
			// The same press came twice.
			return true;
		}
		sandRelease();
		if (empty) {
			return true;
		}
	}
	const auto text = _field->getTextWithAppliedMarkdown();
	if (!qEnvironmentVariableIsEmpty("SANDGRAM_DEMO")) {
		LOG(("Sand hold: on %1, edit %2, scheduled %3, shortcut %4, "
			"empty %5, rich %6, listen %7, removed %8, hidden %9"
			).arg(On(Tool::Undo)
			).arg(_editMsgId ? 1 : 0
			).arg(options.scheduled
			).arg(options.shortcutId
			).arg(text.text.trimmed().isEmpty()
			).arg(shownRichMessage() ? 1 : 0
			).arg(_voiceRecordBar->isListenState()
			).arg((_preview && _preview->draftForSend().removed) ? 1 : 0
			).arg(_scroll->isHidden()));
	}
	if (!On(Tool::Undo)
		|| _editMsgId
		|| options.scheduled
		|| options.shortcutId
		|| text.text.trimmed().isEmpty()
		|| text.text.startsWith('/')
		|| shownRichMessage()
		|| _voiceRecordBar->isListenState()
		|| (_preview && _preview->draftForSend().removed)
		|| (_scroll->isHidden())
		|| showSlowmodeError()) {
		return false;
	}
	_sandHeldText = text;
	_sandHeldOptions = options;
	_sandHeldAt = crl::now();
	clearFieldText();
	_sandHeld = base::make_unique_q<Held>(
		this,
		text.text,
		[=] { crl::on_main(this, [=] { sandTakeBack(true); }); },
		[=] { sandRelease(); });
	_sandHeld->show();
	sandPlace();
	return true;
}

void HistoryWidget::sandRelease() {
	if (!_sandHeld) {
		return;
	}
	_sandHeld = nullptr;
	const auto text = base::take(_sandHeldText);
	const auto options = base::take(_sandHeldOptions);
	const auto typed = _field->getTextWithTags();
	auto sent = false;
	_sandReleasing = true;
	Ui::Sand::Pulse(this);
	sendTextWithTags(text, false, options, [&] { sent = true; });
	_sandReleasing = false;
	if (!sent) {
		// Something is wrong with it, so the text goes back to the field.
		auto back = text;
		if (!typed.text.isEmpty()) {
			back.text += '\n' + typed.text;
		}
		setFieldText(back);
	} else if (!typed.text.isEmpty()) {
		setFieldText(typed);
	}
}

void HistoryWidget::sandTakeBack(bool animated) {
	if (!_sandHeld) {
		return;
	}
	if (animated) {
		const auto from = _sandHeld->bubble();
		Ui::Sand::Fly(this, _sandHeld->picture(), from, _field->geometry());
	}
	_sandHeld = nullptr;
	auto text = base::take(_sandHeldText);
	const auto typed = _field->getTextWithTags();
	if (!typed.text.isEmpty()) {
		text.text += '\n' + typed.text;
	}
	setFieldText(text);
	if (animated) {
		setInnerFocus();
	}
}

void HistoryWidget::sandCheckLayout() {
	using namespace SandTools;
	const auto text = _field->getTextWithTags();
	const auto good = On(Tool::Layout)
		&& _history
		&& !_field->isHidden()
		&& text.tags.isEmpty();
	const auto typed = std::exchange(_sandTyped, text.text);
	if (text.text.isEmpty()) {
		_sandFixRefused = _sandFixKeys = false;
	}
	if (good
		&& !_sandFixRefused
		&& (text.text.size() == typed.size() + 1)
		&& text.text.startsWith(typed)) {
		// Right after the second letter, like the keyboard was right.
		const auto last = text.text.back();
		auto from = -1;
		if (_sandFixKeys || _sandFixed >= 0) {
			// There is no Russian keyboard in the system, or it was not
			// switched yet while the word is typed very fast.
			if ((_sandFixKeys || last.isLetter())
				&& SandKeyboard::ToRussian(last) != last) {
				from = text.text.size() - 1;
			}
		} else {
			from = SandKeyboard::WrongWord(text.text);
			if (from < 0) {
				auto start = int(text.text.size());
				while (start > 0 && !text.text[start - 1].isSpace()) {
					--start;
				}
				const auto word = text.text.mid(start);
				const auto other = (word.size() > 3)
					? OtherLayout(word)
					: QString();
				if (!other.isEmpty()
					&& other == SandKeyboard::ToRussian(word)) {
					from = start;
				}
			}
		}
		if (from >= 0) {
			const auto was = text.text;
			crl::on_main(this, [=] {
				const auto now = _field->getLastText();
				if (!now.startsWith(was)) {
					return;
				}
				if (!_sandFixKeys && _sandFixed < 0) {
					_sandFixed = from;
					_sandFixKeys = !SandKeyboard::Switch(true);
				}
				const auto fixed = now.left(from)
					+ SandKeyboard::ToRussian(now.mid(from));
				_sandTyped = fixed;
				setFieldText({ fixed, {} });
				sandCheckLayout();
			});
			return;
		}
	}
	if (_sandFixed >= 0) {
		// Till the end of the word it can be taken back.
		const auto word = text.text.mid(_sandFixed);
		if (!good
			|| word.isEmpty()
			|| _sandFixRefused
			|| ranges::any_of(word, [](QChar ch) { return ch.isSpace(); })) {
			_sandFixed = -1;
		} else {
			sandShowFix(
				Ui::Sand::Word("Back: ", "Вернуть: ")
					+ SandKeyboard::ToLatin(word));
			return;
		}
	}
	const auto fixed = good
		? OtherLayout(text.text)
		: QString();
	if (fixed.isEmpty()) {
		if (_sandFix) {
			_sandFix->hide();
		}
		return;
	}
	sandShowFix(Ui::Sand::Word("Fix: ", "Исправить: ") + fixed);
}

void HistoryWidget::sandShowFix(const QString &text) {
	using namespace SandTools;
	if (!_sandFix) {
		_sandFix = base::make_unique_q<Pill>(this);
		_sandFix->setClickedCallback([=] {
			if (_sandFixed >= 0) {
				const auto text = _field->getLastText();
				const auto back = text.left(_sandFixed)
					+ SandKeyboard::ToLatin(text.mid(_sandFixed));
				_sandFixed = -1;
				_sandFixKeys = false;
				_sandFixRefused = true;
				SandKeyboard::Switch(false);
				crl::on_main(this, [=] {
					setFieldText({ back, {} });
					setInnerFocus();
				});
				return;
			}
			const auto now = OtherLayout(_field->getLastText());
			if (!now.isEmpty()) {
				crl::on_main(this, [=] {
					setFieldText({ now, {} });
					setInnerFocus();
				});
			}
		});
	}
	_sandFix->setText(
		text,
		width() - 2 * _field->x());
	_sandFix->show();
	sandPlace();
}

void HistoryWidget::sandPlace() {
	const auto bottom = _scroll->y() + _scroll->height();
	if (_sandHeld) {
		_sandHeld->place({ 0, _scroll->y(), width(), _scroll->height() });
		_sandHeld->raise();
	}
	if (_sandFix && !_sandFix->isHidden()) {
		_sandFix->move(
			_field->x(),
			bottom - _sandFix->height() - Ui::Sand::Gap());
		_sandFix->raise();
	}
}

'''

USEFUL = r'''	builder.addSubsectionTitle(rpl::single(Ui::Sand::Word("Useful", "Полезное")));
	{
		using SandTools::Tool;
		const auto add = [&](
				Tool tool,
				const QString &id,
				const QString &title,
				const style::icon *icon) {
			const auto button = builder.addButton({
				.id = u"sandgram/"_q + id,
				.title = rpl::single(title),
				.icon = { icon },
				.toggled = rpl::single(SandTools::On(tool)),
				.keywords = { u"sandgram"_q, id },
			});
			if (button) {
				button->toggledChanges() | rpl::on_next([=](bool on) {
					SandTools::SetOn(tool, on);
				}, button->lifetime());
			}
		};
		add(
			Tool::Layout,
			u"layout"_q,
			Ui::Sand::Word("Fix the keyboard layout", "Исправлять раскладку"),
			&st::menuIconEdit);
		add(
			Tool::Undo,
			u"undo"_q,
			Ui::Sand::Word("5 seconds to undo sending", "Отмена отправки, 5 секунд"),
			&st::menuIconSchedule);
		add(
			Tool::Folders,
			u"folders"_q,
			Ui::Sand::Word("Sort downloads by folders", "Загрузки по папкам"),
			&st::menuIconDownload);
		add(
			Tool::Plain,
			u"plain"_q,
			Ui::Sand::Word("No stories, no similar channels", "Без историй и похожих каналов"),
			&st::menuIconStoriesArchive);
		add(
			Tool::Quiet,
			u"quiet"_q,
			Ui::Sand::Word("Quiet hours", "Тихие часы"),
			&st::menuIconMute);
		const auto time = std::make_shared<rpl::variable<QString>>(
			SandTools::QuietText());
		builder.addButton({
			.id = u"sandgram/quiet-time"_q,
			.title = rpl::single(Ui::Sand::Word("Time and folders", "Время и папки")),
			.icon = { &st::menuIconSchedule },
			.label = time->value(),
			.onClick = [=, window = builder.controller()] {
				SandTools::ShowQuiet(window, [=] {
					*time = SandTools::QuietText();
				});
			},
			.keywords = { u"sandgram"_q, u"quiet"_q },
		});
		builder.addButton({
			.id = u"sandgram/waiting"_q,
			.title = rpl::single(Ui::Sand::Word("Waiting for an answer", "Ждут ответа")),
			.icon = { &st::menuIconChatBubble },
			.onClick = [window = builder.controller()] {
				SandTools::ShowWaiting(window);
			},
			.keywords = { u"sandgram"_q, u"waiting"_q },
		});
		builder.addButton({
			.id = u"sandgram/hide"_q,
			.title = rpl::single(Ui::Sand::Word("Hide everything", "Скрыть всё")),
			.icon = { &st::menuIconLock },
			.label = rpl::single(u"Ctrl + Shift + H"_q),
			.onClick = [] {
				SandTools::ToggleHidden();
			},
			.keywords = { u"sandgram"_q, u"hide"_q },
		});
		const auto weak = builder.addButton({
			.id = u"sandgram/weak"_q,
			.title = rpl::single(Ui::Sand::Word("Weak computer", "Слабый ПК")),
			.icon = { &st::menuIconManage },
			.toggled = rpl::single(Ui::Sand::Weak()),
			.keywords = { u"sandgram"_q, u"weak"_q, u"fps"_q },
		});
		if (weak) {
			weak->toggledChanges() | rpl::on_next([](bool on) {
				Ui::Sand::SetWeak(on);
			}, weak->lifetime());
		}
	}
	builder.addSkip();
	builder.addDividerText(rpl::single(Ui::Sand::Word("Stories disappear after a restart. A weak computer gets less sand.", "Истории исчезнут после перезапуска. Для слабого ПК песка меньше.")));
	builder.addSkip();
'''
