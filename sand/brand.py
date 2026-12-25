"""Sandgram is its own program: its icon, its id for Windows, no Telegram updates."""
import os

PLANET = '''<?xml version="1.0" encoding="UTF-8"?>
<svg width="16px" height="16px" viewBox="0 0 16 16" xmlns="http://www.w3.org/2000/svg">
    <g fill="none" stroke="#000">
        <circle cx="8" cy="8" r="3.9" fill="#000" stroke="none"/>
        <path transform="rotate(-20 8 8)" d="M4.2 6.9C2.1 7.3 .8 7.9 .8 8.6C.8 9.9 4 10.6 8 10.6C12 10.6 15.2 9.9 15.2 8.6C15.2 7.9 13.9 7.3 11.8 6.9" stroke-width="1.1" stroke-linecap="round"/>
    </g>
</svg>
'''


def apply(root, S, edit):
    path = S('platform/win/windows_app_user_model_id.cpp')
    edit(path,
        ('L"Telegram.TelegramDesktop";', 'L"woyd.Sandgram";'),
        ('systemShortcutPath() + u"Telegram.lnk"_q', 'systemShortcutPath() + u"Sandgram.lnk"_q'),
        ('u"Telegram Desktop/Telegram.lnk"_q', 'u"Sandgram/Sandgram.lnk"_q'),
        ('u"Telegram Win (Unofficial)/Telegram.lnk"_q', 'u"Sandgram Desktop/Sandgram.lnk"_q'),
        ('		path += u"Telegram.lnk"_q;', '		path += u"Sandgram.lnk"_q;'))
    # Otherwise an update of Telegram would replace Sandgram.
    edit(S('core/update_checker.cpp'), ('bool UpdaterIsDisabled = false;', 'bool UpdaterIsDisabled = true;'))
    edit(S('window/notifications_manager_default.cpp'), ('u"Telegram Desktop"_q', 'u"Sandgram"_q'))
    edit(S('settings/sections/settings_notifications.cpp'), ('u"Telegram Desktop"_q', 'u"Sandgram"_q'))
    edit(S('boxes/about_box.cpp'), ('u"Telegram Desktop"_q', 'u"Sandgram"_q'))
    edit(S('window/window_restore_shell.cpp'), ('u"Telegram"_q', 'u"Sandgram"_q'))
    edit(S('window/window_saved_windows.cpp'), ('u"Telegram"_q', 'u"Sandgram"_q'))
    edit(S('core/crash_report_window.cpp'), ('u"Telegram"_q', 'u"Sandgram"_q'))
    edit(S('intro/intro_qr.cpp'),
        ('		st::introQrPlane.paintInCenter(p, QRect(QPoint(), size));\n',
         '		const auto logo = QImage(u":/gui/art/logo_256_no_margin.png"_q);\n		const auto skip = size.width() / 6;\n		p.drawImage(\n			QRect(QPoint(), size).marginsRemoved({ skip, skip, skip, skip }),\n			logo);\n'))
    for name in ('tray_monochrome', 'tray_monochrome_attention', 'tray_monochrome_mute'):
        with open(os.path.join(root, 'Resources', 'icons', name + '.svg'), 'w', encoding='utf-8', newline='\n') as f:
            f.write(PLANET)
