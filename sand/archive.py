"""Local deleted-message copies, delivery marks and gift collection controls."""
from pathlib import Path
import shutil


def apply(root, S, edit):
    for ext in ('h', 'cpp'):
        shutil.copy(Path(__file__).with_suffix('.' + ext),
                    S('ui/effects/sand_archive.' + ext))
    edit(Path(root) / 'CMakeLists.txt', ('    ui/effects/sand_tools.cpp\n',
        '    ui/effects/sand_tools.cpp\n    ui/effects/sand_archive.cpp\n    ui/effects/sand_archive.h\n'))

    def patch(name, *pairs):
        header = f'#include "{name}.h"'
        edit(S(name + '.cpp'), (header, header + '\n#include "ui/effects/sand_archive.h"'), *pairs)

    patch('history/history',
        ('	if (newMessage && result->out() && result->isRegular()) {',
         '''	SandArchive::Remember(result, message);
	if (newMessage && result->out() && result->isRegular()) {'''),
        ('void History::addOlderSlice(const QVector<MTPMessage> &slice) {',
         '''void History::addOlderSlice(const QVector<MTPMessage> &serverSlice) {
	const auto slice = SandArchive::Merge(this, serverSlice, true);'''),
        ('void History::addNewerSlice(const QVector<MTPMessage> &slice) {',
         '''void History::addNewerSlice(const QVector<MTPMessage> &serverSlice) {
	const auto slice = SandArchive::Merge(this, serverSlice, false);'''),
        ('void History::clear(ClearType type, bool markEmpty) {',
         '''void History::clear(ClearType type, bool markEmpty) {
	if (type != ClearType::Unload) {
		SandArchive::Clear(this);
	}'''))
    patch('data/data_session',
        ('history->rememberDeletedMessage(messageId.v);', '''if (SandArchive::Deleted(i->second)) {
				continue;
			}
			history->rememberDeletedMessage(messageId.v);'''),
        ('if (const auto item = nonChannelMessage(messageId.v)) {\n			const auto history = item->history();\n			toDestroy.push_back(item);',
         '''if (const auto item = nonChannelMessage(messageId.v)) {
			if (SandArchive::Deleted(item)) {
				continue;
			}
			const auto history = item->history();
			toDestroy.push_back(item);'''),
        ('existing->applyEdition(HistoryMessageEdition(_session, data));\n	});',
         'existing->applyEdition(HistoryMessageEdition(_session, data));\n	});\n	SandArchive::Remember(existing, data);'))
    patch('data/data_histories',
        ('remove.push_back(item);\n			if (item->isRegular()) {',
         'remove.push_back(item);\n			if (SandArchive::Forget(item)) {\n				continue;\n			}\n			if (item->isRegular()) {'))
    edit(S('mainwidget.cpp'),
        ("url + '\\n' + text,","url.isEmpty() ? text : url + '\\n' + text,"),
        ("int(url.size()) + 1,\n		int(url.size()) + 1 + int(text.size()),",
         "url.isEmpty() ? 0 : int(url.size()) + 1,\n		(url.isEmpty() ? 0 : int(url.size()) + 1) + int(text.size()),"))
    patch('window/window_peer_menu',
        ('	const auto itemsList = owner->idsToItems(draft.ids);',
         '''	const auto itemsList = owner->idsToItems(draft.ids);
	if (ranges::any_of(itemsList, &SandArchive::Kept)) {
		SandArchive::SendCopy(show->resolveWindow(), itemsList);
		return nullptr;
	}'''))
    patch('settings/sections/settings_main',
        ('		const auto time = std::make_shared<rpl::variable<QString>>(\n			SandTools::QuietText());', '''		const auto sandAccount = builder.session();
		const auto keepDeleted = builder.addButton({
			.id = u"sandgram/archive"_q,
			.title = rpl::single(Ui::Sand::Word("Save deleted messages", "Сохранять удалённые сообщения")),
			.icon = { &st::menuIconChatBubble },
			.toggled = rpl::single(SandArchive::Enabled(sandAccount)),
			.keywords = { u"sandgram"_q, u"deleted"_q },
		});
		if (keepDeleted) {
			keepDeleted->toggledChanges() | rpl::on_next([=](bool on) {
				SandArchive::Enable(sandAccount, on);
			}, keepDeleted->lifetime());
		}
		const auto marks = std::make_shared<rpl::variable<QString>>(SandArchive::Marks());
		builder.addButton({
			.id = u"sandgram/receipts"_q,
			.title = rpl::single(Ui::Sand::Word("Read receipts", "Отметки прочтения")),
			.icon = { &st::menuIconChatBubble },
			.label = marks->value(),
			.onClick = [=, window = builder.controller()] {
				SandArchive::ChooseMarks(window, [=] {
					*marks = SandArchive::Marks();
				});
			},
			.keywords = { u"sandgram"_q, u"receipts"_q },
		});
		const auto time = std::make_shared<rpl::variable<QString>>(
			SandTools::QuietText());'''))
    edit(S('history/view/history_view_bottom_info.h'),
        ('		QString author;', '		QString author;\n		bool sandDeleted = false;'))
    patch('history/view/history_view_bottom_info',
        ('	result.date = message->dateTime();', '	result.date = message->dateTime();\n	result.sandDeleted = SandArchive::Kept(item);'),
        ('	marked.append(full);', '''	if (_data.sandDeleted) {
		marked.append(SandArchive::Label()).append(u" · "_q);
	}
	marked.append(full);'''),
        ('''		icon.paint(
			p,
			QPoint(right, firstLineBottom) + st::historySendStatePosition,
			outer(right + st::historySendStatePosition.x(), icon));''', '''		const auto pos = QPoint(right, firstLineBottom) + st::historySendStatePosition;
		if (_data.flags & Data::Flag::Sending) {
			icon.paint(p, pos, outer(pos.x(), icon));
		} else {
			const auto center = QPoint(right - style::ConvertScale(18),
				firstLineBottom - style::ConvertScale(9));
			SandArchive::Paint(p, leftToRight ? center : style::rtlpoint(center, outerWidth),
				unread, inverted ? st::historyIconFgInverted->c
				: context.selected() ? st::historyOutIconFgSelected->c : st::historyOutIconFg->c);
		}'''))
    edit(S('ui/chat/chat.style'), ('historySendStateSpace: 24px;', 'historySendStateSpace: 39px;'))
    patch('dialogs/ui/dialogs_layout',
        ('	const auto sendStateIcon = [&]() -> const style::icon* {', '''	auto sandState = -1;
	const auto sendStateIcon = [&]() -> const style::icon* {'''),
        (': item->unread(thread);\n				if (unread)', ''': item->unread(thread);
				sandState = unread ? 1 : 0;
				if (unread)'''),
        ('		rectForName.setWidth(rectForName.width() - st::dialogsSendStateSkip);',
         '''		const auto skip = (sandState < 0) ? st::dialogsSendStateSkip : style::ConvertScale(40);
		rectForName.setWidth(std::max(0, rectForName.width() - skip));'''),
        ('		sendStateIcon->paint(p, rectForName.topLeft() + QPoint(rectForName.width(), 0), context.width);', '''		const auto pos = rectForName.topLeft() + QPoint(rectForName.width(), 0);
		if (sandState < 0) {
			sendStateIcon->paint(p, pos, context.width);
		} else {
			const auto center = pos + QPoint(style::ConvertScale(20), style::ConvertScale(10));
			SandArchive::Paint(p, style::rtlpoint(center, context.width), sandState == 1,
				context.active ? st::dialogsSentIconFgActive->c
				: context.selected ? st::dialogsSentIconFgOver->c : st::dialogsSentIconFg->c);
		}'''))
    edit(S('info/info.style'),
        ('collectionEmptyButton: RoundButton(defaultActiveButton) {', '''collectionEmptyButton: RoundButton(defaultActiveButton) {
	textBg: windowBgOver;
	textBgOver: windowBgRipple;
	textFg: windowFg;
	textFgOver: windowFg;
	ripple: RippleAnimation(defaultRippleAnimation) { color: windowBgRipple; }'''),
        ('collectionAddIcon: IconEmoji {\n	icon: icon {{ "settings/plus", windowFgActive }};',
         'collectionAddIcon: IconEmoji {\n	icon: icon {{ "settings/plus", windowFg }};'),
        ('collectionEmptyTitleMargin:', '''collectionPanelButton: RoundButton(collectionEmptyButton) {
	height: 42px;
	textTop: 12px;
	width: -34px;
}
collectionEmptyTitleMargin:'''))
    edit(S('info/peer_gifts/info_peer_gifts_widget.cpp'),
        ('		button->setText(tr::lng_gift_collection_add_button(', '		button->setFullRadius(true);\n		button->setText(tr::lng_gift_collection_add_button('),
        ('		st::collectionEditBox.button);', '		st::collectionPanelButton);\n	button->setFullRadius(true);'),
        ('const auto buttonTop = st::boxRadius;', 'const auto buttonTop = style::ConvertScale(10);'),
        ('const auto normal = width - 2 * buttonTop;', 'const auto normal = std::max(1, width - 2 * st::boxRadius);'),
        ('bottom->resize(bottom->width(), st::boxRadius + height);', 'bottom->resize(bottom->width(), 2 * buttonTop + height);'))
