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

    patch('history/history', ('\t\tapplyMessageChanges(item, message);\n\t}\n\treturn addNewItem(item, newMessage);',
        '\t\tapplyMessageChanges(item, message);\n\t\tSandArchive::Received(item);\n\t}\n\treturn addNewItem(item, newMessage);'))
    patch('data/data_session',
        ('history->rememberDeletedMessage(messageId.v);', '''SandArchive::Deleted(i->second);
			history->rememberDeletedMessage(messageId.v);'''),
        ('if (const auto item = nonChannelMessage(messageId.v)) {\n			const auto history = item->history();\n			toDestroy.push_back(item);',
         '''if (const auto item = nonChannelMessage(messageId.v)) {
			SandArchive::Deleted(item);
			const auto history = item->history();
			toDestroy.push_back(item);'''),
        ('if (document->loading()) {\n		document->cancel();\n	}\n}\n\nvoid Session::checkPlayingAnimations',
         'if (document->loading() && !SandArchive::Finishing(document)) {\n		document->cancel();\n	}\n}\n\nvoid Session::checkPlayingAnimations'))
    patch('settings/sections/settings_main',
        ('		const auto time = std::make_shared<rpl::variable<QString>>(\n			SandTools::QuietText());', '''		builder.addButton({
			.id = u"sandgram/archive"_q,
			.title = rpl::single(Ui::Sand::Word("Deleted messages", "Удалённые сообщения")),
			.icon = { &st::menuIconDownload },
			.onClick = [window = builder.controller()] {
				SandArchive::Show(window);
			},
			.keywords = { u"sandgram"_q, u"archive"_q },
		});
		const auto marks = std::make_shared<rpl::variable<QString>>(SandArchive::Marks());
		builder.addButton({
			.id = u"sandgram/receipts"_q,
			.title = rpl::single(Ui::Sand::Word("Read receipts", "Отметки прочтения")),
			.icon = { &st::menuIconChatBubble },
			.label = marks->value(),
			.onClick = [=] {
				SandArchive::Cycle();
				*marks = SandArchive::Marks();
			},
			.keywords = { u"sandgram"_q, u"receipts"_q },
		});
		const auto time = std::make_shared<rpl::variable<QString>>(
			SandTools::QuietText());'''))
    patch('history/view/history_view_bottom_info',
        ('''		icon.paint(
			p,
			QPoint(right, firstLineBottom) + st::historySendStatePosition,
			outer(right + st::historySendStatePosition.x(), icon));''', '''		const auto pos = QPoint(right, firstLineBottom) + st::historySendStatePosition;
		const auto extent = outer(pos.x(), icon);
		if ((_data.flags & Data::Flag::Sending)
			|| !SandArchive::Paint(p, pos, extent, unread,
				inverted ? st::historyIconFgInverted->c : st::historyOutIconFg->c)) {
			icon.paint(p, pos, extent);
		}'''))
    patch('dialogs/ui/dialogs_layout',
        ('	const auto sendStateIcon = [&]() -> const style::icon* {', '''	auto sandState = -1;
	const auto sendStateIcon = [&]() -> const style::icon* {'''),
        (': item->unread(thread);\n				if (unread)', ''': item->unread(thread);
				sandState = unread ? 1 : 0;
				if (unread)'''),
        ('		sendStateIcon->paint(p, rectForName.topLeft() + QPoint(rectForName.width(), 0), context.width);', '''		const auto pos = rectForName.topLeft() + QPoint(rectForName.width(), 0);
		if (sandState < 0 || !SandArchive::Paint(p, pos, context.width, sandState == 1,
				context.active ? st::dialogsSentIconFgActive->c
				: context.selected ? st::dialogsSentIconFgOver->c : st::dialogsSentIconFg->c)) {
			sendStateIcon->paint(p, pos, context.width);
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
