"""Delivery marks and gift collection controls, by SKRTLY."""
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

    patch('settings/sections/settings_main',
        ('		const auto time = std::make_shared<rpl::variable<QString>>(\n			SandTools::QuietText());', '''		const auto marks = std::make_shared<rpl::variable<QString>>(SandArchive::Marks());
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
    patch('history/view/history_view_bottom_info',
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
